import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"
import { FieldControls, type FieldControlsProps } from "./field_controls"
import { Icon } from "@/components/ui/icon"
import { sortErrors, type ValueError } from "@/lib/api"
import { Errors } from "@/components/ui/errors"
import { cn } from "@/lib/utils"

import lock from "@/icons/lock.svg?no-inline"
import pencil from "@/icons/pencil.svg?no-inline"
import { SpinnerButtons } from "@/components/ui/spinner_buttons"

type BasicType = "string" | "integer" | "float"

export interface BasicFieldProps extends FieldControlsProps {
  name: string
  type: BasicType
  value: string
  onChange: (value: string) => void
  locked?: boolean
  changed?: boolean
  errors?: ValueError[]
}

function sanitize(input: string, type: BasicType) {
  switch (type) {
    case "integer":
      return input.replace(/[^0-9-]/g, "").trim()
    case "float":
      return input.replace(/[^0-9.-]/g, "").trim()
    default:
      return input.replace(/[\n\r]/g, "")
  }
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

export function BasicField({
  name,
  type,
  value,
  onChange,
  locked = false,
  changed = false,
  errors = [],
  ...props
}: BasicFieldProps) {
  const id = `${name}-${Math.random().toString(16).slice(2)}`

  const handleOnChange = (value: string) => {
    const sanitized = sanitize(value, type)
    onChange(sanitized)
  }

  const handleOnIncrement = (delta: number) => {
    // this should work even if the current value is empty, but "init" to zero on first input
    if (typeof value === "undefined" || !value) {
      onChange("0")
      return
    }

    // always parse float to handle both ints and floats
    const num = parseFloat(value || "") || 0
    const adjusted = num + delta
    // round to int if type is integer, otherwise keep the "original" float value
    const newValue = type === "integer" ? Math.round(adjusted).toString() : adjusted.toString()
    onChange(newValue)
  }

  const handleKeyDown = (e: React.KeyboardEvent<HTMLInputElement>) => {
    if (e.key === "ArrowUp") {
      e.preventDefault()
      handleOnIncrement(1)
    } else if (e.key === "ArrowDown") {
      e.preventDefault()
      handleOnIncrement(-1)
    }
  }

  const sortedErrors = sortErrors(errors)
  const firstError = sortedErrors.at(0)
  const errorBorder = firstError ? errorBorders[firstError.level] : ""
  const errorBg = firstError ? errorBackgrounds[firstError.level] : ""

  return (
    <>
      <div
        className={cn(
          locked && "opacity-50",
          "group col-span-full row-span-2 grid grid-cols-subgrid grid-rows-subgrid items-center gap-1"
        )}
      >
        <div className={`${changed ? "bg-changed" : "bg-transparent"} ml-1 h-full w-[3px]`} />
        <Label htmlFor={id}>{name}</Label>
        <span>=</span>
        <div
          className={cn(
            errorBg,
            "relative col-start-4 row-span-full grid grid-cols-subgrid grid-rows-subgrid rounded-md"
          )}
        >
          <div className="relative">
            <Input
              type="text"
              id={id}
              name={name}
              value={value}
              onChange={(e) => {
                handleOnChange(e.target.value)
              }}
              onKeyDown={type !== "string" ? handleKeyDown : undefined}
              disabled={locked}
              className={`peer ${errorBorder ? "" : "group-hover:border-input"} ${errorBorder}`}
              role={type === "string" ? "textbox" : "spinbutton"}
            />
            <div
              className={cn(
                "pointer-events-none absolute bottom-0 right-0 top-0 flex items-center justify-center opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100",
                locked && "opacity-100"
              )}
            >
              {locked ? (
                <Icon url={lock} gid="lock" />
              ) : type === "string" ? (
                <Icon url={pencil} gid="pencil" className="fill-current stroke-none" />
              ) : (
                <SpinnerButtons controls={id} onIncrement={handleOnIncrement} className="pointer-events-auto flex-1" />
              )}
            </div>
          </div>
          <Errors errors={sortedErrors} />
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
