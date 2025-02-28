import { Sidebar } from "@/components/sidebar"
import { Field } from "@/config_workarea/field"
import { ConfigSchema, Field as ConfigField, FieldSchema, SectionSchema } from "@/lib/api"
import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { useConfigQuery, useSchemaQuery } from "@/lib/queries"
import { useDataStore } from "@/lib/store"
import { ConfigNode, findConfig, findSchemaNode } from "@/lib/utils"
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
  return (
    <div className="col-span-full">
      <div>{schema.multiValued ? parent[parent.length - 1] : schema.name}</div>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1 pl-4">
        {config.map(([key, value]) => {
          // The value is a Section if it is an Array.
          if (Array.isArray(value)) {
            // For each Section, we would generally find its Schema and render
            // the SectionEditor. On the other hand, multiValued Sections will
            // reuse its own Schema for each value.
            const sectionSchema = schema.multiValued ? schema : schema.sections?.find((s) => s.key === key)
            if (!sectionSchema) {
              console.log("missing sectionSchema")
              return // TODO this should never happen
            }

            return (
              <SectionEditor
                key={key}
                config={value}
                schema={sectionSchema}
                parent={parent.concat(key)}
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
          }

          const fieldSchema = schema.fields?.find((f) => f.name === key)
          if (!fieldSchema) {
            console.log("missing fieldSchema")
            return // TODO this should never happen
          }
          return (
            <FieldEditor
              key={key}
              field={value}
              schema={fieldSchema}
              onChange={(newField) => {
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
      </div>
    </div>
  )
}

function ConfigEditor({
  config,
  schema,
  filter,
  onChange
}: {
  onChange: (node: ConfigNode[]) => void
  config: ConfigNode[]
  schema: ConfigSchema
  filter: string[]
}) {
  return (
    <>
      {findConfig(config, filter).map(([key, section]) => {
        const sectionSchema = findSchemaNode(schema as SectionSchema, filter)

        if (!sectionSchema) {
          console.log("missing sectionSchema", filter)
          return // TODO
        }

        return (
          <SectionEditor
            key={key}
            config={section as ConfigNode[]}
            schema={sectionSchema as SectionSchema}
            parent={filter}
            onChange={(s) => {
              onChange(
                // Since we're updating a slice of the overall Config, we use
                // immer to perform the update.
                produce(config, (draft: ConfigNode[]) => {
                  // Find the slice
                  const slice = findConfig(draft, filter)
                  // Filter by the section
                  const node = slice.find((s) => s[0] === key)
                  // Update
                  if (node) {
                    node[1] = s
                  }
                })
              )
            }}
          />
        )
      })}
    </>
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
