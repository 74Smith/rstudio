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

  const value = field[1]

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
        onChange([schema.name, { ...value, value: null }])
      }}
      onUndo={() => {
        const node = findDraftField(mapConfig(lastFetchedConfig), key)
        const newValue = node?.[1]
        if (newValue) {
          setDirty(key, false)
          onChange([schema.name, newValue])
        } else {
          setDirty(key, false)
          onChange([schema.name, { value: null, version: null }])
        }
      }}
      onChange={(e) => {
        setDirty(key, true)
        onChange([schema.name, { ...value, value: e }])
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
  const items = config[1] ?? []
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
            value={config[0]}
            onChange={(e) => {
              // TODO: Implement rename functionality
              setDirty(parent.concat(e.target.value), true)
              setDirty(parent.concat(schema.key), true)
              onChange([e.target.value, items], parent.concat(schema.key))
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
                onChange([schema.key, null])
              }}
            />
          )}
        </div>
      </div>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1 pl-4">
        {schema.fields?.map((fieldSchema) => {
          const key = fieldSchema.name

          // Find the Field
          let value: DraftField | undefined = items.find((c) => c[0] === key)

          // Fallback to a stub
          let stub = false
          if (!value) {
            stub = true
            value = [schema.key, { version: null, value: null }]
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
                  onChange([schema.key, newConfig])
                  return
                }

                onChange([
                  schema.key,
                  items.map((c) => {
                    // Update only this field
                    if (c[0] === key) {
                      return newField
                    }
                    return c
                  })
                ])
              }}
            />
          )
        })}

        {schema.sections?.map((sectionSchema, index) => {
          const key = sectionSchema.key
          let value: DraftSection | undefined = items.find((c) => c[0] === key)

          let stub = false
          if (!value) {
            stub = true
            value = [key, []]
          }

          return (
            <SectionEditor
              key={index}
              config={value}
              schema={sectionSchema}
              parent={parent.concat(schema.key)}
              onChange={(newSection, deleteKey) => {
                if (stub) {
                  console.log("stub1")
                  const newConfig = [...items]
                  newConfig.push(newSection)
                  onChange([schema.key, newConfig])
                  return
                }
                onChange(
                  [
                    schema.key,
                    items.map((c) => {
                      // Update only this section
                      if (c[0] === key) {
                        return newSection
                      }
                      return c
                    })
                  ],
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
  const sections = config[1] ?? []

  return (
    <>
      <div>{schema.name}</div>
      <div
        onClick={() => {
          console.log("onAdd")
          const newSections = [...sections]
          newSections.unshift(["", []])
          setDirty(parent.concat(schema.key), true)
          onChange([schema.key, newSections])
        }}
      >
        Add New
      </div>
      {sections.map((item, index) => {
        const [key, value] = item ?? []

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
                [
                  schema.key,
                  sections.map((c, idx) => {
                    // Update only this section
                    if (index === idx) {
                      return newSection
                    }
                    return c
                  })
                ],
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
  const config = findDraftSection(configProp, filter) ?? [filter.slice(1)[0], []]
  const schema = findSchemaNode(schemaProp, filter) as SectionSchema | undefined
  if (!schema) {
    console.log("ConfigEditor: no schema")
    return
  }

  // We cannot slice to a single field
  if (!Array.isArray(config)) {
    return
  }

  return (
    <SectionEditor
      config={config}
      schema={schema}
      parent={filter.slice(0, filter.length - 1)} // Slice off the last key
      onChange={(newSection, deleteKey) => {
        onChange(
          // Since we're updating a slice of the overall Config, we use
          // immer to perform the update.
          produce(configProp, (draft: DraftConfig) => {
            // This section will drill down the Config and create new values that do not exist
            let node: (DraftField | DraftSection)[] = draft
            filter.forEach((key) => {
              let newNode = node.find((node) => node[0] === key)?.[1]
              if (!newNode) {
                const newNewNode: DraftSection = [key, []]
                newNode = [newNewNode]
                node.unshift(newNewNode)
              }

              node = newNode
            })

            // Find the slice
            const slice = findDraftSection(draft, filter)
            // Update its value
            if (slice) {
              slice[1] = newSection[1]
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

              const parentItems = parent[1]
              if (!parentItems) {
                return
              }

              // Only delete the section if it is persisted
              const lastFetched = findDraftSection(mapConfig(lastFetchedConfig), deleteKey)
              if (lastFetched) {
                parentItems.push([deleteKeyName, null])
              }
            }
          })
        )
      }}
    />
  )
}
