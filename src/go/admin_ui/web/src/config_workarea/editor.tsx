import { Input } from "@/components/ui/input"
import { Field as FieldComponent } from "@/config_workarea/field"
import { ConfigSchema, FieldSchema, SectionSchema } from "@/lib/api"
import { useDataStore, useIsDirty } from "@/lib/store"
import {
  DraftConfig,
  DraftField,
  DraftSection,
  findDraftField,
  findDraftSection,
  findSchemaNode,
  mapConfig
} from "@/lib/utils"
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
  const key = parent.concat(schema.name)
  const { setDirty, lastFetchedConfig } = useDataStore()
  const isDirty = useIsDirty(key)

  const value = field.value

  if (!value) {
    return
  }

  return (
    <FieldComponent
      schema={schema}
      value={value}
      changed={isDirty}
      onMarkClear={() => {
        setDirty(key, true)
        onChange({ ...field, value: { ...value, value: null } })
      }}
      onUndo={() => {
        const oldField = findDraftField(mapConfig(lastFetchedConfig), key)
        if (oldField) {
          setDirty(key, false)
          onChange(oldField)
        } else {
          setDirty(key, false)
          onChange({ type: "field", key: schema.name, value: { value: null, version: null } })
        }
      }}
      onChange={(e) => {
        setDirty(key, true)
        console.log("=", { ...field, value: { ...value, value: e } })
        onChange({ ...field, value: { ...value, value: e } })
      }}
    />
  )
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
  const items = config.value ?? []
  const { setDirty, lastFetchedConfig } = useDataStore()

  if (schema.multiValued) {
    return <MultiValueSectionEditor config={config} schema={schema} parent={parent} onChange={onChange} />
  }

  return (
    <div className="col-span-full">
      <div className="flex items-center justify-between bg-gray-100">
        {editableName ? (
          <Input
            type="text"
            value={config.key}
            onChange={(e) => {
              // TODO: Implement rename functionality
              setDirty(parent.concat(e.target.value), true)
              setDirty(parent.concat(schema.key), true)
              onChange({ ...config, key: e.target.value }, parent.concat(schema.key))
            }}
          />
        ) : (
          schema.name
        )}
        <div>
          {showControls && (
            <FieldControls
              onUndo={() => {
                console.log("onUndo")
                const key = parent.concat(schema.key)
                const section = findDraftSection(mapConfig(lastFetchedConfig), key)
                if (section) {
                  setDirty(key, true)
                  onChange(section)
                } else {
                  console.warn("Node not found")
                }
              }}
              onMarkClear={() => {
                console.log("onMarkClear")
                const key = parent.concat(schema.key)
                setDirty(key, true)
                onChange({ type: "section", key: schema.key, value: null })
              }}
            />
          )}
        </div>
      </div>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1 pl-4">
        {schema.fields?.map((fieldSchema) => {
          const key = fieldSchema.name

          // Find the Field
          let value: DraftField | undefined = items.find((c) => c.key === key)

          // Fallback to a stub
          let stub = false
          if (!value) {
            stub = true
            value = { type: "field", key, value: { version: null, value: null } }
          }

          return (
            <FieldEditor
              key={key}
              field={value}
              schema={fieldSchema}
              parent={parent.concat(schema.key)}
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
          const key = sectionSchema.key
          let value: DraftSection | undefined = items.find((c) => c.key === key)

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
              parent={parent.concat(schema.key)}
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
  const sections = config.value ?? []

  return (
    <>
      <div>{schema.name}</div>
      <div
        onClick={() => {
          console.log("onAdd")
          const newSections = [...sections]
          newSections.unshift({ type: "section", key: "", value: [] })
          setDirty(parent.concat(schema.key), true)
          onChange({ ...config, value: newSections })
        }}
      >
        Add New
      </div>
      {sections.map((item, index) => {
        const { key, value } = item

        // Do not render null Sections
        if (value === null) {
          return null
        }

        return (
          <SectionEditor
            editableName
            showControls
            // key={[item[0], index].join(".")} // index isn't good enough because we are adding to the array
            config={item as DraftSection} // multi-valued schemas are always sections
            schema={{ ...schema, multiValued: false, name: key, key }}
            parent={parent.concat(schema.key)}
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

            let node: (DraftField | DraftSection)[] = draft
            filter.forEach((key) => {
              let newNode = node.find((node) => node.key === key)?.value
              if (!newNode) {
                const newNewNode: DraftSection = { type: "section", key, value: [] }
                newNode = [newNewNode]
                node.unshift(newNewNode)
              }

              node = newNode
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
              if (!deleteKeyName) {
                return
              }
              const parent = findDraftSection(draft, deleteParentKey)
              if (!parent) {
                return
              }

              const parentItems = parent.value
              if (!parentItems) {
                return
              }

              // Only delete the section if it is persisted
              const lastFetched = findDraftSection(mapConfig(lastFetchedConfig), deleteKey)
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
