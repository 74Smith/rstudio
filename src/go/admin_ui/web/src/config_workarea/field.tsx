import { Label } from "@/components/ui/label"
import { FieldControls, type FieldControlsProps } from "./field_controls"
import { Icon } from "@/components/ui/icon"
import {
  FieldSchema,
  Field as ConfigField,
  sortErrors,
  type ValidationError,
  FieldSchemaType,
  FieldSchemaValue
} from "@/lib/api"
import { Errors } from "@/components/ui/errors"
import { cn } from "@/lib/utils"
import { Children, useMemo } from "react"
import { InputProps } from "./input"
import { StringInput } from "./string_input"
import { BooleanInput } from "./boolean_input"
import { NumberInput } from "./number_input"

import lock from "@/icons/lock.svg?no-inline"
import { StringListInput } from "./string_list_input"

export interface FieldWrapperProps extends FieldControlsProps {
  name: string
  locked?: boolean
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
  name,
  id,
  locked = false,
  changed = false,
  errors = [],
  children,
  ...props
}: FieldWrapperProps) {
  const input = Children.only(children)

  const errorLevel = errors.at(0)?.level
  const errorBg = errorLevel ? errorBackgrounds[errorLevel] : ""

  return (
    <>
      <div
        className={cn(
          locked && "opacity-50",
          "group col-span-full row-span-2 grid grid-cols-subgrid grid-rows-subgrid gap-1"
        )}
      >
        <div className={`${changed ? "bg-changed" : "bg-transparent"} ml-1 h-full w-[3px]`} />
        <Label className="leading-9" htmlFor={id}>
          {name}
        </Label>
        {locked ? (
          <Icon url={lock} gid="lock" />
        ) : (
          <div className="min-w-6 justify-self-center text-center leading-9">=</div>
        )}
        <div
          className={cn(
            errorBg,
            "relative col-start-4 row-span-full grid grid-cols-subgrid grid-rows-subgrid rounded-md"
          )}
        >
          {input ?? <div />}
          <Errors errors={errors} />
        </div>
        {locked ? (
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
  value: ConfigField
  disableInput?: boolean
  changed?: boolean
  errors?: ValidationError[]
  onChange?: InputProps<FieldSchemaValue>["onChange"]
}

export function Field({ schema, value: field, changed, disableInput, onChange, errors = [], ...props }: FieldProps) {
  const id = useMemo(() => `${schema.name}-${Math.random().toString(16).slice(2)}`, [schema])

  const sortedErrors = sortErrors(errors)
  const errorLevel = sortedErrors.at(0)?.level
  const errorBorder = errorLevel ? errorBorders[errorLevel] : ""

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
            value={field.value as string | undefined}
            onChange={onChange}
            disabled={disableInput ?? schema.locked}
          />
        )
      case "boolean":
        return (
          <BooleanInput
            schema={schema}
            className={cn("absolute right-0 self-center", errorBorder)}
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
            value={field.value as string[]}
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

  return (
    <FieldWrapper {...props} id={id} changed={changed} locked={schema.locked} name={schema.name} errors={sortedErrors}>
      {selectInput(schema.type)}
    </FieldWrapper>
  )
}
