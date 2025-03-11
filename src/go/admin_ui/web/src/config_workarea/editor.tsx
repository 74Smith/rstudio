import { Field as FieldComponent } from "@/config_workarea/field"
import { ConfigSchema, Field, FieldSchema, SectionSchema } from "@/lib/api"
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
import { Input } from "@/components/ui/input"

function FieldEditor({
  field,
  schema,
  parent,
  onChange
}: {
  field: Field
  schema: FieldSchema
  parent: string[]
  onChange: (value?: Field) => void
}) {
  const key = parent.concat(schema.name)
  const { setDirty, lastFetchedConfig } = useDataStore()
  const isDirty = useIsDirty(key)

  return (
    <FieldComponent
      schema={schema}
      value={field}
      changed={isDirty}
      onMarkClear={() => {
        setDirty(key, true)
        onChange({ ...field, value: null })
      }}
      onUndo={() => {
        const node = findDraftField(mapConfig(lastFetchedConfig), key)
        const value = node[1]
        if (value) {
          setDirty(key, false)
          onChange(value)
        } else {
          setDirty(key, false)
          onChange({ value: null, version: null })
        }
      }}
      onChange={(e) => {
        setDirty(key, true)
        onChange({ ...field, value: e })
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
  onChange: (node: DraftConfig) => void
  config: DraftSection
  schema: SectionSchema
  parent: string[]
  editableName?: boolean
  showControls?: boolean
}) {
  const items = config[1].filter((x) => x !== null)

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
              console.log("onRename: ", e.target.value)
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
              }}
              onMarkClear={() => {
                console.log("onMarkClear")
              }}
            />
          )}
        </div>
      </div>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1 pl-4">
        {schema.fields?.map((fieldSchema) => {
          const key = fieldSchema.name

          // Find the Field
          let value = items.find((c) => c[0] === key)?.[1] as Field | null

          // Fallback to a stub
          let stub = false
          if (!value) {
            stub = true
            value = { version: null, value: null }
          }

          return (
            <FieldEditor
              key={key}
              field={value}
              schema={fieldSchema}
              parent={parent.concat(schema.key)}
              onChange={(newField) => {
                if (stub) {
                  const newConfig = [...config[1]]
                  newConfig.push([key, newField])
                  onChange(newConfig)
                  return
                }

                onChange(
                  items.map((c) => {
                    // Update only this field
                    if (c[0] === key) {
                      return [key, newField]
                    }
                    return c
                  })
                )
              }}
            />
          )
        })}

        {schema.sections?.map((sectionSchema, index) => {
          const key = sectionSchema.key
          let value = config[1].find((c) => c[0] === key)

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
              onChange={(newSection) => {
                if (stub) {
                  const newConfig = [...config[1]]
                  newConfig.push([key, newSection])
                  onChange(newConfig)
                  return
                }
                onChange(
                  items.map((c) => {
                    // Update only this section
                    if (c[0] === key) {
                      return [key, newSection]
                    }
                    return c
                  })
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
  onChange: (node: DraftConfig) => void
  config: DraftSection
  schema: SectionSchema
  parent: string[]
}) {
  const items = config[1].filter((x) => x !== null)

  return (
    <>
      <div>{schema.name}</div>
      {items.map((item, index) => {
        const [key] = item
        return (
          <SectionEditor
            editableName
            showControls
            key={index}
            config={item as DraftSection} // multi-valued schemas are always sections
            schema={{ ...schema, multiValued: false, name: key, key }}
            parent={parent.concat(schema.key)}
            onChange={(newSection) => {
              onChange(
                items.map((c) => {
                  // Update only this section
                  if (c[0] === key) {
                    return [key, newSection]
                  }
                  return c
                }) as DraftConfig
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
      onChange={(newSection) => {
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
              slice[1] = newSection
            }
          })
        )
      }}
    />
  )
}
