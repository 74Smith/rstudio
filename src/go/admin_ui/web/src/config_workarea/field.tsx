import { Errors } from "@/components/ui/errors"
import { Label } from "@/components/ui/label"
import { FieldSchema, FieldSchemaType, FieldSchemaValue, sortErrors, type ValidationError } from "@/lib/api"
import { cn, DraftField } from "@/lib/utils"
import { Children, useMemo } from "react"
import { BooleanInput } from "./boolean_input"
import { FieldControls, type FieldControlsProps } from "./field_controls"
import { InputProps } from "./input"
import { NumberInput } from "./number_input"
import { SchemaInfo, SchemaInfoProps } from "./schema_info"
import { StringInput } from "./string_input"
import { StringListInput } from "./string_list_input"

import { Lock } from "@/icons/lock"
import { applyAndValidate } from "@/lib/validations"

export interface FieldWrapperProps extends FieldControlsProps, SchemaInfoProps {
  schema: FieldSchema
  changed?: boolean
  id?: string
  errors?: ValidationError[]
  children?: React.ReactNode
}

export function FieldWrapper({
  schema,
  id,
  changed = false,
  errors = [],
  children,
  onSetToDefault,
  ...props
}: FieldWrapperProps) {
  const input = Children.only(children)

  return (
    <>
      <div
        className={cn(
          schema.locked && "opacity-50",
          "group col-span-full row-span-2 grid grid-cols-subgrid grid-rows-subgrid gap-1"
        )}
      >
        <Label className="col-span-2 flex leading-9" htmlFor={id}>
          <span className={`${changed ? "bg-changed" : "bg-transparent"} ml-1 mr-2 mt-2.5 inline-block h-4 w-0.5`} />
          {schema.name}
        </Label>
        {schema.locked ? (
          <Lock />
        ) : (
          <div className="flex min-w-6 gap-1 justify-self-center text-center leading-9">
            <SchemaInfo schema={schema} onSetToDefault={onSetToDefault} />=
          </div>
        )}
        <div
          className={cn(
            "relative col-start-4 row-span-full grid grid-cols-subgrid grid-rows-subgrid items-center rounded-md"
          )}
        >
          {input ?? <div />}
          {/* BooleanInputs are smaller than the others. Pull errors component tighter */}
          <Errors errors={errors} className={cn("-mt-1", schema.type === "boolean" && "-mt-3")} />
        </div>
        {schema.locked ? (
          <>
            <div className="size-9" />
            <div className="size-9" />
          </>
        ) : (
          <FieldControls {...props} />
        )}
      </div>
    </>
  )
}

export interface FieldProps extends FieldControlsProps {
  schema: FieldSchema
  value: DraftField
  disableInput?: boolean
  changed?: boolean
  errors?: ValidationError[]
  onChange?: InputProps<DraftField>["onChange"]
}

export function Field({
  schema,
  value: field,
  changed,
  disableInput,
  onChange: onChangeProp,
  errors = field.errors ?? [],
  ...props
}: FieldProps) {
  const id = useMemo(() => `${schema.name}-${Math.random().toString(16).slice(2)}`, [schema])

  const sortedErrors = sortErrors(errors)

  const onChange = (value: FieldSchemaValue) => {
    const newField = applyAndValidate(field, schema, value)
    onChangeProp?.(newField)
  }

  const selectInput = (type: FieldSchemaType) => {
    switch (type) {
      case "float":
      case "int":
        return (
          <NumberInput
            schema={schema}
            field={field}
            id={id}
            type={type}
            value={field.value as number | undefined}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
          />
        )
      case "boolean":
        return (
          <BooleanInput
            schema={schema}
            field={field}
            id={id}
            value={field.value as boolean | undefined}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
          />
        )
      case "string-list":
        return (
          <StringListInput
            schema={schema}
            field={field}
            id={id}
            value={field.value as string[] | undefined}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
          />
        )
      case "string":
      default:
        return (
          <StringInput
            schema={schema}
            field={field}
            id={id}
            value={field.value as string | undefined}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
          />
        )
    }
  }

  const handleOnSetToDefault = (value: FieldSchemaValue) => {
    onChange(value ?? null)
  }

  return (
    <FieldWrapper
      {...props}
      id={id}
      onSetToDefault={handleOnSetToDefault}
      changed={changed}
      schema={schema}
      errors={sortedErrors}
      showClear={!!field.source}
    >
      {selectInput(schema.type)}
    </FieldWrapper>
  )
}
