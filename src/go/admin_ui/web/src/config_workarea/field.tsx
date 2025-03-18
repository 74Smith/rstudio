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

const errorBorders = {
  error: "border-error border-2",
  warning: "border-warning border-2",
  info: "border-info border-2"
}

const errorBackgrounds = {
  error: "bg-error/10",
  warning: "bg-warning/10",
  info: "bg-info/10"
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

  const errorLevel = errors.at(0)?.level
  const errorBg = errorLevel ? errorBackgrounds[errorLevel] : ""

  return (
    <>
      <div
        className={cn(
          schema.locked && "opacity-50",
          "group col-span-full row-span-2 grid grid-cols-subgrid grid-rows-subgrid gap-1"
        )}
      >
        <div className={`${changed ? "bg-changed" : "bg-transparent"} ml-1 h-full w-[3px]`} />
        <Label className="leading-9" htmlFor={id}>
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
            errorBg,
            "relative col-start-4 row-span-full grid grid-cols-subgrid grid-rows-subgrid items-center rounded-md"
          )}
        >
          {input ?? <div />}
          <Errors errors={errors} />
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
  const errorLevel = sortedErrors.at(0)?.level
  const errorBorder = errorLevel ? errorBorders[errorLevel] : ""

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
            className={errorBorder}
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
            className={cn("ml-3", errorBorder)}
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
            className={errorBorder}
            id={id}
            value={field.value as string | undefined}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
          />
        )
    }
  }

  const handleOnSetToDefault = (value: FieldSchemaValue) => {
    if (typeof value === "undefined" || value === null) {
      return
    }
    onChange(value)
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
