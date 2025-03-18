import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Field as FieldComponent } from "@/config_workarea/field"
import { ConfigSchema, FieldSchema, SectionSchema } from "@/lib/api"
import { useDataStore } from "@/lib/store"
import {
  buildField,
  buildSection,
  DraftConfig,
  DraftField,
  DraftSection,
  findDraftSection,
  findSchemaNode,
  isDraftField
} from "@/lib/utils"
import { applyAndValidate } from "@/lib/validations"
import { produce } from "immer"
import { FieldControls } from "./field_controls"
import { Pencil } from "@/icons/pencil"

function FieldEditor({
  field,
  schema,
  onChange
}: {
  field: DraftField
  schema: FieldSchema
  parent: string[]
  onChange: (field: DraftField) => void
}) {
  return (
    <FieldComponent
      schema={schema}
      value={field}
      changed={field.dirty}
      onMarkClear={() => {
        onChange(applyAndValidate(field, schema, null, { dirty: true }))
      }}
      onUndo={() => {
        // Apply the oldField value or fallback to null
        const oldValue = isDraftField(field.source) ? field.source.value : null
        onChange(applyAndValidate(field, schema, oldValue, { dirty: false, remove: false }))
      }}
      onChange={(e) => {
        // TODO: this value is always defined, but this callback signature matches the FieldInput props.
        if (e) {
          onChange({ ...e, dirty: true, remove: false })
        }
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
  onChange: (node: DraftSection) => void
  config: DraftSection
  schema: SectionSchema
  parent: string[]
  editableName?: boolean
  showControls?: boolean
}) {
  const currentPath = [...parent, schema.key]
  const { lastFetchedConfig } = useDataStore()

  return (
    <div className="col-span-full">
      <div className="group grid min-h-9 grid-cols-[1fr_repeat(2,max-content)] items-center justify-between gap-1 bg-gray-100">
        {editableName ? (
          <div className="relative">
            <Input
              type="text"
              value={config.rename ?? config.key}
              className="peer"
              onChange={(e) => {
                onChange({ ...config, rename: e.target.value, dirty: true })
              }}
            />
            <div className="pointer-events-none absolute bottom-0 right-0 top-0 flex items-center justify-center opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100">
              <Pencil />
            </div>
          </div>
        ) : (
          <span className="p-2">{schema.name}</span>
        )}
        {showControls && (
          <FieldControls
            showClear={!!schema.multiValued}
            onUndo={() => {
              console.log("onUndo")
              const key = currentPath
              const section = findDraftSection(lastFetchedConfig, key)
              if (section) {
                onChange({ ...section })
              } else {
                console.warn("Node not found")
              }
            }}
            onMarkClear={() => {
              onChange({ ...config, fields: [], sections: [], dirty: true, remove: true })
            }}
          />
        )}
      </div>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1 pl-4">
        {schema.fields?.map((fieldSchema) => {
          const key = fieldSchema.name

          // Find the Field
          let field = config.fields?.find((f) => f.key === key)

          // Fallback to a stub
          let stub = false
          if (!field) {
            stub = true
            field = buildField({ key, schema: fieldSchema, version: null, value: null })
          }

          // Do not show Fields marked for removal
          if (field.remove) {
            return
          }

          return (
            <FieldEditor
              key={field.cid}
              field={field}
              schema={fieldSchema}
              parent={currentPath}
              onChange={(newField) => {
                // If the Field is stubbed, we need to insert it
                if (stub) {
                  onChange({ ...config, fields: [...(config.fields ?? []), newField] })
                  return
                }

                // newly-added fields have no source
                // if marked for removal or not dirty, then they should not count
                // towards the list of changes
                if (!newField.source && (newField.remove || !newField.dirty)) {
                  onChange({
                    ...config,
                    fields: config.fields?.filter((c) => {
                      // remove this field
                      return c.cid !== newField.cid
                    })
                  })
                  return
                }

                // Otherwise, find and replace it.
                onChange({
                  ...config,
                  fields: config.fields?.map((c) => {
                    // Update only this field
                    if (c.cid === field.cid) {
                      return newField
                    }
                    return c
                  })
                })
              }}
            />
          )
        })}

        {schema.sections?.map((sectionSchema) => {
          if (sectionSchema.multiValued) {
            return (
              <MultiValueSectionEditor
                key={config.cid}
                config={config}
                schema={sectionSchema}
                parent={currentPath}
                onChange={onChange}
              />
            )
          }

          const key = sectionSchema.key
          let value = config.sections?.find((s) => s.key === key)

          let stub = false
          if (!value) {
            stub = true
            value = buildSection({ key, fields: [], sections: [], schema: sectionSchema })
          }

          return (
            <SectionEditor
              key={value.cid}
              config={value}
              schema={sectionSchema}
              parent={currentPath}
              onChange={(newSection) => {
                // If the Section is stubbed, we need to insert it
                if (stub) {
                  onChange({ ...config, sections: [...(config.sections ?? []), newSection] })
                  return
                }

                // completely remove the section if it is newly-added
                if (!newSection.source && (newSection.remove || !newSection.dirty)) {
                  onChange({
                    ...config,
                    sections: config.sections?.filter((c) => {
                      // remove this section
                      return c.cid !== newSection.cid
                    })
                  })
                  return
                }

                // Otherwise, find and replace it.
                onChange({
                  ...config,
                  sections: config.sections?.map((c) => {
                    // Update only this section
                    if (c.cid === value.cid) {
                      return newSection
                    }
                    return c
                  })
                })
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
  return (
    <>
      {config.sections?.map((item) => {
        const { key } = item

        // Do not render items marked for removal or null values
        if (item.remove) {
          return null
        }

        return (
          <SectionEditor
            editableName
            showControls
            key={item.cid}
            config={item} // multi-valued schemas are always sections
            schema={{ ...schema, name: key, key }}
            parent={parent}
            onChange={(newSection) => {
              // completely remove the section if it is newly-added
              if (!newSection.source && (newSection.remove || !newSection.dirty)) {
                onChange({
                  ...config,
                  sections: config.sections?.filter((c) => {
                    // remove this section
                    return c.cid !== newSection.cid
                  })
                })
                return
              }

              onChange({
                ...config,
                sections: config.sections?.map((c) => {
                  // Update only this section
                  if (c.cid === item.cid) {
                    return newSection
                  }
                  return c
                })
              })
            }}
          />
        )
      })}
      <Button
        onClick={() => {
          console.log("onAdd")
          const newSections = [...(config.sections ?? [])]
          newSections.push(buildSection({ key: "", fields: [], sections: [], schema }))
          onChange({ ...config, sections: newSections, dirty: true })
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
  const schema = findSchemaNode(schemaProp, filter) as SectionSchema | undefined
  if (!schema) {
    console.log("ConfigEditor: no schema")
    return
  }

  // If Config cannot be found, fallback to an empty section.
  const config =
    findDraftSection(configProp, filter) ??
    // Stub Config fallback
    buildSection({
      key: filter.slice(1)[0],
      sections: [],
      fields: [],
      schema
    })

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
            // Find the slice
            const slice = findDraftSection(draft, filter)
            // Update its value
            if (slice) {
              // TODO this seems weird
              slice.sections = newSection.sections
              slice.fields = newSection.fields
              slice.rename = newSection.rename
              slice.remove = newSection.remove
              slice.dirty = newSection.dirty
              slice.errors = newSection.errors
            }
          })
        )
      }}
    />
  )
}
