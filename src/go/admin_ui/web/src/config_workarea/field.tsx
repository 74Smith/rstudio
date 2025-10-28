import { Errors } from "@/components/ui/errors"
import { Label } from "@/components/ui/label"
import { FieldSchema, FieldSchemaType, FieldSchemaValue, sortErrors, type ValidationError } from "@/lib/api"
import { cn, DraftField } from "@/lib/utils"
import { Children, useMemo } from "react"
import { BooleanInput } from "./boolean_input"
import { FieldControls, type FieldControlsProps } from "./field_controls"
import { InputElementProps } from "./input"
import { NumberInput } from "./number_input"
import { SchemaInfo, SchemaInfoProps } from "./schema_info"
import { StringInput } from "./string_input"
import { StringListInput } from "./string_list_input"

import { Lock } from "@/icons/lock"
import { applyAndValidate } from "@/lib/validations"
import { EnumInput } from "./enum_input"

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
        data-testid="field-row"
        data-type="field"
        data-field-name={schema.name}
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
  value: DraftField
  disableInput?: boolean
  changed?: boolean
  errors?: ValidationError[]
  onChange?: InputElementProps<DraftField>["onChange"]
}

export function Field({
  value: field,
  changed,
  disableInput,
  onChange: onChangeProp,
  errors = field.errors,
  ...props
}: FieldProps) {
  const schema = field.schema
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
            field={field}
            id={id}
            type={type}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
            data-testid="input"
            data-type={type}
          />
        )
      case "boolean":
        return (
          <BooleanInput
            field={field}
            id={id}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
            data-testid="input"
            data-type={type}
          />
        )
      case "string-list":
        return (
          <StringListInput
            field={field}
            id={id}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
            data-testid="input"
            data-type={type}
          />
        )
      case "string":
        return (schema.constraints?.inList?.length ?? 0) > 0 ? (
          <EnumInput field={field} id={id} onChange={onChange} disabled={disableInput ?? schema.locked} />
        ) : (
          <StringInput field={field} id={id} onChange={onChange} disabled={disableInput ?? schema.locked} />
        )
      default:
        return (
          <StringInput
            field={field}
            id={id}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
            data-testid="input"
            data-type={type}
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
