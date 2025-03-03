import { Sidebar } from "@/components/sidebar"
import { Field } from "@/config_workarea/field"
import { Field as ConfigField, ConfigSchema, FieldSchema, SectionSchema } from "@/lib/api"
import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { useConfigQuery, useSchemaQuery } from "@/lib/queries"
import { useDataStore } from "@/lib/store"
import { ConfigNode, findConfig, findSchema } from "@/lib/utils"
import { produce } from "immer"
import { useSearchParams } from "react-router"

function FieldEditor({
  field,
  schema,
  onChange
}: {
  field: ConfigField
  schema: FieldSchema
  onChange: (value: ConfigField) => void
}) {
  return (
    <Field
      schema={schema}
      value={field}
      onChange={(e) => {
        onChange({ ...field, value: e })
      }}
    />
  )
}

function SectionEditor({
  config,
  schema,
  parent,
  onChange
}: {
  onChange: (node: ConfigNode[]) => void
  config: ConfigNode[]
  schema: SectionSchema
  parent: string[]
}) {
  if (schema.multiValued) {
    return (
      <>
        {config.map(([key, value], index) => {
          return (
            <SectionEditor
              key={index}
              config={value as ConfigNode[]} // multi-valued schemas are always sections
              schema={{ ...schema, multiValued: false, name: key }}
              parent={parent}
              onChange={(newSection) => {
                onChange(
                  config.map((c) => {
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
      </>
    )
  }

  return (
    <div className="col-span-full">
      <div>{schema.name}</div>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1 pl-4">
        {schema.fields?.map((fieldSchema) => {
          const key = fieldSchema.name

          // TODO: Should this falllback to the default here? If not multi-valued, probably. If multi-valued, probably not.
          let value = config.find((c) => c[0] === key)?.[1] as ConfigField | undefined

          let stub = false
          if (!value) {
            stub = true
            value = { version: null, value: fieldSchema.default }
          }

          return (
            <FieldEditor
              key={key}
              field={value}
              schema={fieldSchema}
              onChange={(newField) => {
                if (stub) {
                  const newConfig = [...config]
                  newConfig.push([key, newField])
                  onChange(newConfig)
                  return
                }

                onChange(
                  config.map((c) => {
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
          let value = config.find((c) => c[0] === key)?.[1] as ConfigNode[] | undefined
          let stub = false
          if (!value) {
            stub = true
            value = []
          }

          return (
            <SectionEditor
              key={index}
              config={value}
              schema={sectionSchema}
              parent={parent.concat(key)}
              onChange={(newSection) => {
                if (stub) {
                  const newConfig = [...config]
                  newConfig.push([key, newSection])
                  onChange(newConfig)
                  return
                }
                onChange(
                  config.map((c) => {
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

export function ConfigEditor({
  config: configProp,
  schema: schemaProp,
  filter,
  onChange
}: {
  onChange: (node: ConfigNode[]) => void
  config: ConfigNode[]
  schema: ConfigSchema
  filter: string[]
}) {
  // If Config cannot be found, fallback to an empty [].
  const config = findConfig(configProp, filter)?.[1] ?? []

  const schema = findSchema(schemaProp, filter.slice(1)) as SectionSchema | undefined
  if (!schema) {
    console.log("ConfigEditor: no schema")
    return // TODO
  }

  return (
    <SectionEditor
      config={config}
      schema={schema}
      parent={filter}
      onChange={(newSection) => {
        onChange(
          // Since we're updating a slice of the overall Config, we use
          // immer to perform the update.
          produce(configProp, (draft: ConfigNode[]) => {
            // This section will drill down the Config and create new values that do not exist
            let node = draft
            filter.forEach((key) => {
              let newNode = node.find((node) => node[0] === key)
              if (!newNode) {
                const newNewNode: ConfigNode = [key, []]
                newNode = newNewNode
                node[1].unshift(newNewNode)
              }

              node = newNode
            })

            // Find the slice
            const slice = findConfig(draft, filter)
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

export function EditorPage() {
  const [searchParams] = useSearchParams()
  const key = searchParams.get("key")

  const { isPending, isError } = useSchemaQuery()
  const { isPending: configIsPending } = useConfigQuery()
  const { schema, config } = useDataStore()

  const { updateValue, insertSection, clearValue, removeSection, setNodes } = useDataStore()

  if (configIsPending || isPending) {
    return <div>Loading...</div>
  }

  if (isError) {
    return <div>Error!</div>
  }

  return (
    <div className="flex flex-row">
      <Sidebar schema={schema} />
      <div className="flex-1">
        <ConfigEditor
          config={config}
          schema={schema}
          filter={key?.split(".") ?? []}
          onChange={(s) => {
            setNodes(s)
          }}
        />

        <form>
          <div
            onClick={() => {
              updateValue(
                ["workbench", "distributedWorkloads", "local", "resourceLimits", "*", "allow-custom-resources"],
                true
              )
            }}
          >
            Click me to update "distributedWorkloads.local.resourceLimits.*.allow-custom-resources" to "true"
          </div>

          <div
            onClick={() => {
              clearValue(["workbench", "distributedWorkloads", "local", "resourceProfiles", "medium", "name"])
            }}
          >
            Click me to remove a "distributedWorkloads.local.resourceProfiles.medium.name" field.
          </div>

          <div
            onClick={() => {
              removeSection(["workbench", "distributedWorkloads", "local", "resourceLimits", "@posit-super-users"])
            }}
          >
            Remove distributedWorkloads.local.resourceLimits.@posit-super-users
          </div>
          <div
            onClick={() => {
              insertSection(
                ["workbench", "distributedWorkloads", "local", "resourceLimits"],
                "@posit-super-users",
                MOCK_RESOURCE_LIMIT
              )
            }}
          >
            Click me to add a new Resource Limit named "@posit-super-users"
          </div>
        </form>
      </div>
    </div>
  )
}
