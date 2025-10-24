import { Button } from "@/components/ui/button"
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from "@/components/ui/card"
import { Errors } from "@/components/ui/errors"
import { Input } from "@/components/ui/input"
import { Markdown } from "@/components/ui/markdown"
import { Field as FieldComponent } from "@/config_workarea/field"
import { Pencil } from "@/icons/pencil"
import { FieldSchema, SectionSchema, sortErrors } from "@/lib/api"
import { findDirtyNodes } from "@/lib/store"
import {
  buildField,
  buildSection,
  cn,
  DraftConfig,
  DraftField,
  DraftSection,
  findDraftSection,
  findTitle
} from "@/lib/utils"
import { applyAndValidate, clearDuplicateKeyErrorsIfNone, renameSection } from "@/lib/validations"
import { produce } from "immer"
import { InfoIcon } from "lucide-react"
import { FieldControls } from "./field_controls"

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
      value={field}
      changed={field.dirty}
      markCleared={field.remove}
      onMarkClear={() => {
        onChange(applyAndValidate(field, schema, null, { remove: true }))
      }}
      onUndo={() => {
        // skip validation and undo directly to the source state
        const source = field.source
        if (source) {
          onChange({ ...source, source })
        } else {
          // no source means also reset its value and metadata
          onChange({ ...field, errors: [], remove: false, dirty: false, value: null })
        }
      }}
      onChange={(e) => {
        // TODO: this value is always defined, but this callback signature matches the FieldInput props.
        if (e) {
          // Field components can change to `null` values. Mark these fields for removal.
          onChange({ ...e, remove: e.value === null })
        }
      }}
    />
  )
}

function SectionEditor({
  selectedConfig,
  config,
  schema,
  parent,
  onChange,
  onRemove,

  editableName = false,
  showControls = true
}: {
  onChange: (node: DraftSection) => void
  onRemove?: (node: DraftSection) => void
  selectedConfig: DraftSection
  config: DraftSection
  schema: SectionSchema
  parent: string[]
  editableName?: boolean
  showControls?: boolean
}) {
  const currentPath = [...parent, schema.key]

  // TODO: take out the filtering step when we move to actual field-level versioning
  const sortedErrors = sortErrors(config.errors).filter((e) => e.type !== "version_mismatch")

  const dirty = findDirtyNodes(config).length > 0

  // Only show the Section header if one of...
  const showHeader =
    // there are fields
    (schema.fields?.length ?? 0) > 0 ||
    // its children are multi-valued sections
    !!schema.sections?.some((s) => s.multiValued) ||
    // it has a description
    Boolean(schema.description) ||
    // it has any errors
    config.errors.length > 0

  return (
    <>
      <div
        data-path={currentPath.join(".")}
        data-type="section"
        data-testid="section-header"
        className={cn(!showHeader && "hidden", "relative col-span-full mb-2 mt-6 pl-1.5", schema.multiValued && "mt-0")}
      >
        <div className={cn("bg-changed absolute top-0 h-full w-0.5 -translate-x-1", !dirty && "invisible")} />
        <div className={cn("min-h-9", "group rounded-md", schema.multiValued && "bg-input-light")}>
          <div className="flex items-center justify-between gap-1">
            {editableName ? (
              <div data-testid="section-name-editable" className="relative flex-1">
                <Input
                  autoFocus={config.autoFocus}
                  onFocus={() => {
                    // Only autoFocus once
                    onChange({ ...config, autoFocus: false })
                  }}
                  type="text"
                  value={config.rename ?? config.key}
                  className="peer border-0 font-medium outline-none focus-visible:ring-0 focus-visible:ring-transparent"
                  placeholder={`${config.schema.name} Name`}
                  onChange={(e) => {
                    onChange(renameSection(config, e.target.value))
                  }}
                />
                <Pencil className="pointer-events-none absolute right-0 top-1/2 -translate-y-1/2 opacity-0 peer-hover:opacity-100" />
              </div>
            ) : (
              <h2 data-testid="section-name" className="flex-1 px-2 text-2xl font-medium">
                {findTitle(config, selectedConfig)}
              </h2>
            )}
            {showControls && (
              <FieldControls
                showClear={schema.multiValued === true}
                showUndo={Boolean(config.source)}
                onUndo={() => {
                  const source = config.source
                  if (source) {
                    // When replacing the Section, we set itself as the source so you can undo consecutively.
                    onChange({ ...source, source })
                  }
                }}
                onMarkClear={() => {
                  // multiValued sections without a source call the parent to have itself removed
                  if (config.schema.multiValued && !config.source) {
                    onRemove?.(config)
                    return
                  }
                  onChange({ ...config, fields: [], sections: [], errors: [], dirty: true, remove: true })
                }}
              />
            )}
          </div>

          <Errors className={cn("-mt-1 rounded-b-md")} errors={sortedErrors} />

          {schema.description && (
            <div className="prose mb-6 max-w-2xl px-2">
              <Markdown>{schema.description}</Markdown>
              {schema.docUrl && schema.docUrlLabel && (
                <p>
                  <a href={schema.docUrl} target="_blank">
                    <Button variant={"outline"}>
                      <InfoIcon className="inline h-4 w-4" />
                      Documentation: {schema.docUrlLabel}
                    </Button>
                  </a>
                </p>
              )}
            </div>
          )}
        </div>
      </div>

      <div
        data-path={currentPath.join(".")}
        data-type="section"
        data-testid="section-content"
        className={cn(
          "col-span-full grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)]",
          schema.multiValued && "mb-6"
        )}
      >
        {schema.fields?.map((fieldSchema) => {
          const key = fieldSchema.name

          // Find the Field
          let field = config.fields?.find((f) => f.key === key)

          // Fallback to a stub
          let stub = false
          if (!field) {
            stub = true
            field = buildField({ key, schema: fieldSchema, value: null })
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
                selectedConfig={selectedConfig}
                config={config}
                schema={sectionSchema}
                parent={currentPath}
                onChange={(newSection) => {
                  onChange(clearDuplicateKeyErrorsIfNone(newSection))
                }}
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
              selectedConfig={selectedConfig}
              config={value}
              schema={sectionSchema}
              parent={currentPath}
              onChange={(newSection) => {
                // If the Section is stubbed, we need to insert it
                if (stub) {
                  onChange({ ...config, sections: [...(config.sections ?? []), newSection] })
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
    </>
  )
}

/**
 * MultiValueSectionEditor iterates over its items and renders each in the
 * context of a common schema.
 */
function MultiValueSectionEditor({
  selectedConfig,
  config,
  schema,
  parent,
  onChange
}: {
  onChange: (node: DraftSection, deleteKey?: string[]) => void
  selectedConfig: DraftSection
  config: DraftSection
  schema: SectionSchema
  parent: string[]
}) {
  // Callback when adding a new section
  const onAdd = () => {
    const newSections = [...(config.sections ?? [])]
    const newConfig = { ...config, sections: newSections }
    newSections.push(
      buildSection({
        key: "",
        fields: [],
        sections: [],
        schema,
        autoFocus: true,
        dirty: true
      })
    )

    onChange(newConfig)
  }

  // Filter the list of sections to show.
  const sections = config.sections?.filter((s) => !s.remove) ?? []

  // Empty state
  if (sections.length === 0) {
    return (
      <>
        <Card className="col-span-full mt-4 w-96">
          <CardHeader>
            <CardTitle>No {schema.name}</CardTitle>
            <CardDescription>You haven't added a {schema.name} yet.</CardDescription>
          </CardHeader>
          <CardContent>
            <p>
              <Button onClick={onAdd}>Add {schema.name}</Button>
            </p>
          </CardContent>
        </Card>
      </>
    )
  }

  return (
    <>
      {sections.map((item) => {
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
            selectedConfig={selectedConfig}
            config={item} // multi-valued schemas are always sections
            schema={{ ...schema, name: key, key }}
            parent={parent}
            onRemove={(section) => {
              const newSection = clearDuplicateKeyErrorsIfNone({
                ...config,
                sections: config.sections?.filter((s) => s.cid !== section.cid)
              })

              onChange(newSection)
            }}
            onChange={(newSection) => {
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
      <div className="col-span-full">
        <Button
          data-testid="add-multivalue"
          onClick={onAdd}
          variant={"ghost"}
          className="text-foreground bg-input-light my-2 min-h-9 w-full rounded-md text-center text-sm font-medium"
        >
          Add New {schema.name}
        </Button>
      </div>
    </>
  )
}

export function ConfigEditor({
  config: configProp,
  filter,
  onChange
}: {
  onChange: (node: DraftConfig) => void
  config: DraftConfig
  filter: string[]
}) {
  // If Config cannot be found, fallback to the root
  const config = findDraftSection(configProp, filter) ?? configProp
  const schema = config.schema

  return (
    <SectionEditor
      selectedConfig={config}
      config={config}
      schema={schema}
      parent={filter.slice(0, filter.length - 1)} // Slice off the last key
      onChange={(newSection) => {
        onChange(
          // Since we're updating a slice of the overall Config, we use
          // immer to perform the update.
          produce(configProp, (draft: DraftConfig) => {
            // Find the slice
            const slice = findDraftSection(draft, filter) ?? draft
            // Update its value

            // TODO this seems weird
            slice.sections = newSection.sections
            slice.fields = newSection.fields
            slice.rename = newSection.rename
            slice.remove = newSection.remove
            slice.dirty = newSection.dirty
            slice.errors = newSection.errors
          })
        )
      }}
    />
  )
}
