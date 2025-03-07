import { Sidebar } from "@/components/sidebar"
import { Field } from "@/config_workarea/field"
import { MainToolbar } from "@/config_workarea/main_toolbar"
import { Field as ConfigField, ConfigSchema, FieldSchema, SectionSchema } from "@/lib/api"
import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { useConfigQuery, useStatusQuery, useSaveConfig, useSchemaQuery, useValidateConfig } from "@/lib/queries"
import { useDataStore, useIsDirty } from "@/lib/store"
import { ConfigNode, findConfig, findSchemaNode, mapConfig } from "@/lib/utils"
import { produce } from "immer"
import { useSearchParams } from "react-router"

function FieldEditor({
  field,
  schema,
  parent,
  onChange
}: {
  field: ConfigField
  schema: FieldSchema
  parent: string[]
  onChange: (value?: ConfigField) => void
}) {
  const key = parent.concat(schema.name)
  const { setDirty, lastFetchedConfig } = useDataStore()
  const isDirty = useIsDirty(key)

  return (
    <Field
      schema={schema}
      value={field}
      changed={isDirty}
      onMarkClear={() => {
        setDirty(key, true)
        onChange({ ...field, value: null })
      }}
      onUndo={() => {
        const node = findConfig(mapConfig(lastFetchedConfig), key)
        const value = node?.[1]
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
        {config[1].map((item, index) => {
          const [key] = item
          return (
            <SectionEditor
              key={index}
              config={item as ConfigNode[]} // multi-valued schemas are always sections
              schema={{ ...schema, multiValued: false, name: key }}
              parent={parent.concat(key)}
              onChange={(newSection) => {
                onChange(
                  config[1].map((c) => {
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
          let value = config[1]?.find((c) => c[0] === key)?.[1] as ConfigField | undefined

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
              parent={parent}
              onChange={(newField) => {
                if (stub) {
                  const newConfig = [...config[1]]
                  newConfig.push([key, newField])
                  onChange(newConfig)
                  return
                }

                onChange(
                  config[1].map((c) => {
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
          let value = config[1]?.find((c) => c[0] === key) as ConfigNode[] | undefined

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
              parent={parent.concat(key)}
              onChange={(newSection) => {
                if (stub) {
                  const newConfig = [...config[1]]
                  newConfig.push([key, newSection])
                  onChange(newConfig)
                  return
                }
                onChange(
                  config[1].map((c) => {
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
  // If Config cannot be found, fallback to an empty section.
  const config = findConfig(configProp, filter) ?? [filter.slice(1), []]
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
      parent={filter}
      onChange={(newSection) => {
        onChange(
          // Since we're updating a slice of the overall Config, we use
          // immer to perform the update.
          produce(configProp, (draft: ConfigNode[]) => {
            // This section will drill down the Config and create new values that do not exist
            let node = draft
            filter.forEach((key) => {
              let newNode = node.find((node) => node[0] === key)?.[1]
              if (!newNode) {
                const newNewNode: ConfigNode = [key, []]
                newNode = newNewNode
                node.unshift(newNewNode)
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
  const { isPending: statusIsPending } = useStatusQuery()
  const { schema, config } = useDataStore()
  const {
    mutate: save,
    isError: isSaveError,
    isPending: isSavePending,
    isSuccess: isSaveSuccess,
    reset: resetSave
  } = useSaveConfig()
  const {
    mutate: validate,
    isError: isValidateError,
    isPending: isValidatePending,
    isSuccess: isValidateSuccess,
    reset: resetValidate
  } = useValidateConfig()

  const { updateValue, insertSection, clearValue, removeSection, setNodes } = useDataStore()

  if (configIsPending || isPending) {
    return <div>Loading...</div>
  }

  if (isError) {
    return <div>Error!</div>
  }

  return (
    <div
      className="absolute inset-0 gap-1"
      style={{
        display: "grid",
        gridTemplateAreas: `"sidebar main-toolbar" "sidebar main-content"`,
        gridTemplateColumns: "max-content 1fr",
        gridTemplateRows: "max-content 1fr"
      }}
    >
      <div style={{ gridArea: "sidebar" }}>
        <Sidebar schema={schema} />
      </div>
      <div style={{ gridArea: "main-toolbar" }}>
        <MainToolbar pending={statusIsPending} />
      </div>
      <div className="overflow-auto" style={{ gridArea: "main-content" }}>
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
          <div
            onClick={() => {
              // Disable while pending
              if (isSavePending) {
                return
              }

              // Click to reset after success or failure. Actual implementation will be dependent on the UX.
              if (isSaveError || isSaveSuccess) {
                resetSave()
                return
              }

              save()
            }}
          >
            {isSavePending
              ? "Saving..."
              : isSaveSuccess
                ? "Saved! Click to reset."
                : isSaveError
                  ? `Something went wrong. Click to reset.`
                  : "Save"}
          </div>
          <div
            onClick={() => {
              // Disable while pending
              if (isValidatePending) {
                return
              }

              // Click to reset after success or failure. Actual implementation will be dependent on the UX.
              if (isValidateError || isValidateSuccess) {
                resetValidate()
                return
              }

              validate()
            }}
          >
            {isValidatePending
              ? "Validating..."
              : isValidateSuccess
                ? "Valid! Click to reset."
                : isValidateError
                  ? `Not Valid! Click to reset`
                  : "Validate"}
          </div>
        </form>
      </div>
    </div>
  )
}
