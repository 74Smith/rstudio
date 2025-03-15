import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Field as FieldComponent } from "@/config_workarea/field"
import { ConfigSchema, FieldSchema, SectionSchema } from "@/lib/api"
import { useDataStore, useIsDirty } from "@/lib/store"
import {
  DraftConfig,
  DraftField,
  DraftNode,
  DraftSection,
  findDraftField,
  findDraftSection,
  findSchemaNode,
  isDraftField,
  isDraftSection
} from "@/lib/utils"
import { applyAndValidate } from "@/lib/validations"
import { produce } from "immer"
import { FieldControls } from "./field_controls"

function FieldEditor({
  field,
  schema,
  parent,
  onChange
}: {
  field: DraftField
  schema: FieldSchema
  parent: string[]
  onChange: (field: DraftField) => void
}) {
  const key = [...parent, schema.name]
  const { setDirty, lastFetchedConfig } = useDataStore()
  const isDirty = useIsDirty(key)

  return (
    <FieldComponent
      schema={schema}
      value={field}
      changed={isDirty}
      onMarkClear={() => {
        // Mark dirty
        setDirty(key, true)
        onChange(applyAndValidate(field, schema, null))
      }}
      onUndo={() => {
        // Mark clean
        setDirty(key, false)

        // Apply the oldField value or fallback to null
        const oldField = findDraftField(lastFetchedConfig, key)
        onChange(applyAndValidate(field, schema, oldField?.value ?? null))
      }}
      onChange={(e) => {
        // Mark dirty
        setDirty(key, true)

        // TODO: this value is always defined, but this callback signature matches the FieldInput props.
        if (e) {
          onChange(e)
        }
      }}
    />
  )
}

function findFieldInItems(items: DraftNode[], key: string) {
  const found = items.find((item) => item.key === key)
  if (isDraftField(found)) {
    return found
  }
}

function findSectionInItems(items: DraftNode[], key: string) {
  const found = items.find((item) => item.key === key)
  if (isDraftSection(found)) {
    return found
  }
}

function SectionEditor({
  config,
  schema,
  parent,
  onChange,

  editableName = false,
  showControls = true
}: {
  onChange: (node: DraftSection, deleteKey?: string[]) => void
  config: DraftSection
  schema: SectionSchema
  parent: string[]
  editableName?: boolean
  showControls?: boolean
}) {
  const items = config.value
  const currentPath = [...parent, schema.key]
  const { setDirty, lastFetchedConfig } = useDataStore()

  return (
    <div className="col-span-full">
      <div className="grid min-h-9 grid-cols-[1fr_repeat(2,max-content)] items-center justify-between gap-1 bg-gray-100">
        {editableName ? (
          <Input
            type="text"
            value={config.key}
            onChange={(e) => {
              // TODO: Implement rename functionality
              setDirty([...parent, e.target.value], true)
              setDirty(currentPath, true)
              onChange({ ...config, key: e.target.value }, currentPath)
            }}
          />
        ) : (
          <span className="p-2">{schema.name}</span>
        )}
        {showControls && (
          <FieldControls
            showClear={!!schema.fields}
            onUndo={() => {
              console.log("onUndo")
              const key = currentPath
              const section = findDraftSection(lastFetchedConfig, key)
              if (section) {
                setDirty(key, false)
                onChange(section)
              } else {
                console.warn("Node not found")
              }
            }}
            onMarkClear={() => {
              console.log("onMarkClear")
              const key = currentPath
              setDirty(key, true)
              onChange({ ...config, remove: true })
            }}
          />
        )}
      </div>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1 pl-4">
        {schema.fields?.map((fieldSchema) => {
          const key = fieldSchema.name

          // Find the Field
          let value = findFieldInItems(items, key)

          // Fallback to a stub
          let stub = false
          if (!value) {
            stub = true
            value = { type: "field", key, version: null, value: null }
          }

          return (
            <FieldEditor
              key={key}
              field={value}
              schema={fieldSchema}
              parent={currentPath}
              onChange={(newField) => {
                console.log("onChange: ", newField)
                if (stub) {
                  const newConfig = [...items]
                  newConfig.push(newField)
                  onChange({ type: "section", key: schema.key, value: newConfig })
                  return
                }

                onChange({
                  ...config,
                  value: items.map((c) => {
                    // Update only this field
                    if (c.key === key) {
                      return newField
                    }
                    return c
                  })
                })
              }}
            />
          )
        })}

        {schema.sections?.map((sectionSchema, index) => {
          if (sectionSchema.multiValued) {
            return (
              <MultiValueSectionEditor
                key={index}
                config={config}
                schema={sectionSchema}
                parent={currentPath}
                onChange={onChange}
              />
            )
          }

          const key = sectionSchema.key
          let value = findSectionInItems(items, key)

          let stub = false
          if (!value) {
            stub = true
            value = { type: "section", key, value: [] }
          }

          return (
            <SectionEditor
              key={index}
              config={value}
              schema={sectionSchema}
              parent={currentPath}
              onChange={(newSection, deleteKey) => {
                if (stub) {
                  const newConfig = [...items]
                  newConfig.push(newSection)
                  onChange({ type: "section", key: schema.key, value: newConfig })
                  return
                }
                onChange(
                  {
                    ...config,
                    value: items.map((c) => {
                      // Update only this section
                      if (c.key === key) {
                        return newSection
                      }
                      return c
                    })
                  },
                  deleteKey
                )
              }}
            />
          )
        })}
      </div>
    </div>
  )
}

/**
 * MultiValueSectionEditor iterates over its items and renders each in the
 * context of a common schema.
 */
function MultiValueSectionEditor({
  config,
  schema,
  parent,
  onChange
}: {
  onChange: (node: DraftSection, deleteKey?: string[]) => void
  config: DraftSection
  schema: SectionSchema
  parent: string[]
}) {
  const { setDirty } = useDataStore()
  const sections = config.value

  return (
    <>
      {sections.map((item, index) => {
        const { key, value } = item

        // Do not render null Sections
        if (value === null) {
          return null
        }

        return (
          <SectionEditor
            key={index}
            editableName
            showControls
            // key={[item[0], index].join(".")} // index isn't good enough because we are adding to the array
            config={item as DraftSection} // multi-valued schemas are always sections
            schema={{ ...schema, multiValued: false, name: key, key }}
            parent={[...parent]}
            onChange={(newSection, deleteKey) => {
              onChange(
                {
                  ...config,
                  value: sections.map((c, idx) => {
                    // Update only this section
                    if (index === idx) {
                      return newSection
                    }
                    return c
                  })
                },
                deleteKey
              )
            }}
          />
        )
      })}
      <Button
        onClick={() => {
          console.log("onAdd")
          const newSections = [...sections]
          newSections.push({ type: "section", key: "", value: [] })
          setDirty([...parent, schema.key], true)
          onChange({ ...config, value: newSections })
        }}
      >
        Add New {schema.name}
      </Button>
    </>
  )
}

export function ConfigEditor({
  config: configProp,
  schema: schemaProp,
  filter,
  onChange
}: {
  onChange: (node: DraftConfig) => void
  config: DraftConfig
  schema: ConfigSchema
  filter: string[]
}) {
  const { lastFetchedConfig } = useDataStore()
  // If Config cannot be found, fallback to an empty section.
  const config = findDraftSection(configProp, filter) ?? { type: "section", key: filter.slice(1)[0], value: [] }
  const schema = findSchemaNode(schemaProp, filter) as SectionSchema | undefined
  if (!schema) {
    console.log("ConfigEditor: no schema")
    return
  }

  return (
    <SectionEditor
      config={config}
      schema={schema}
      parent={filter.slice(0, filter.length - 1)} // Slice off the last key
      onChange={(newSection, deleteKey) => {
        console.log("onchangE!", newSection)
        onChange(
          // Since we're updating a slice of the overall Config, we use
          // immer to perform the update.
          produce(configProp, (draft: DraftConfig) => {
            // This section will drill down the Config and create new values that do not exist

            let node = draft
            filter.forEach((key) => {
              if (!isDraftSection(node)) {
                return
              }
              let found = node.value.find((node) => node.key === key)
              if (!found) {
                found = { type: "section", key, value: [] }
                node.value.push(found)
              }

              node = found
            })

            // Find the slice
            const slice = findDraftSection(draft, filter)
            // Update its value
            if (slice) {
              slice.value = newSection.value
            }

            // If there is a `deleteKey` property, attempt to delete it.
            if (deleteKey) {
              const deleteParentKey = [...deleteKey]
              const deleteKeyName = deleteParentKey.pop()
              const parent = findDraftSection(draft, deleteParentKey)
              if (!parent) {
                return
              }

              const parentItems = parent.value

              // Only delete the section if it is persisted
              const lastFetched = findDraftSection(lastFetchedConfig, deleteKey)
              if (lastFetched) {
                // TODO: Hard-coding the delete key to a Section, but theoretically it could be a Field. Currently we only use delete keys for Sections though.
                parentItems.push({ type: "section", key: deleteKeyName, value: null })
              }
            }
          })
        )
      }}
    />
  )
}
