import { Input } from "@/components/ui/input"
import { cn, filterNotBlank } from "@/lib/utils"
import { useMemo, useState } from "react"
import { InputElementProps } from "./input"

import { Button } from "@/components/ui/button"
import { Minus } from "@/icons/minus"
import { Plus } from "@/icons/plus"

function sanitize(input: string) {
  return input.replace(/[\n\r,]/g, "")
}

export function StringListInput({
  name,
  id,
  field,
  onChange,
  disabled,
  className,
  ...props
}: InputElementProps<string[]>) {
  const [focusLast, setFocusLast] = useState(false)
  const propValues = field.value as string[] | null

  const values = useMemo(() => {
    if (!propValues || propValues.length === 0) {
      // TODO: We currently do not support default values defined by the API.
      // The frontend is hardcoded to always default to `[""]`
      return [""]
    }
    return propValues
  }, [propValues])

  const handleOnChange = (index: number, newValue: string) => {
    const sanitized = sanitize(newValue)
    const value = values.toSpliced(index, 1, sanitized)

    // If all values are blank, treat the string-list as null.
    if (!value.some(filterNotBlank)) {
      onChange?.(null)
      return
    }

    onChange?.(value)
  }

  const handleOnBlur = () => {
    const trimmed = values.map((value) => value.trim())

    // Use `join("")` to serialize the comparisons
    if (trimmed.join("") === values.join("")) {
      return
    }

    onChange?.(trimmed)
  }

  const handleOnAdd = () => {
    onChange?.(values.concat(""))
    setFocusLast(true)
  }

  const handleOnRemove = (index: number) => {
    onChange?.(values.toSpliced(index, 1))
  }

  const hasError = field.errors.length > 0

  return (
    <div className={cn("relative", className)} {...props}>
      {values.map((value, index) => (
        <div key={index} className="group relative">
          <Input
            className={cn(
              "group-hover:border-input mb-1",
              hasError && "border-error group-hover:border-error outline-error focus-visible:ring-error"
            )}
            type="text"
            id={index === values.length - 1 ? id : undefined}
            name={name}
            value={value}
            disabled={disabled}
            onChange={(e) => {
              handleOnChange(index, e.target.value)
            }}
            onBlur={handleOnBlur}
            autoFocus={focusLast && index === values.length - 1}
            onFocus={() => {
              setFocusLast(false)
            }}
            role="textbox"
          />
          {values.length > 1 && (
            <Button
              variant="fieldControl"
              size="icon"
              aria-label={`Remove item ${(index + 1).toString()}`}
              title={`Remove item ${(index + 1).toString()}`}
              className="absolute right-0 top-0 opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100"
              disabled={disabled}
              onClick={() => {
                handleOnRemove(index)
              }}
            >
              <Minus size="sm" />
            </Button>
          )}
        </div>
      ))}
      <Button
        variant="fieldControl"
        size="icon"
        aria-label="Add item"
        title="Add item"
        disabled={disabled}
        onClick={() => {
          handleOnAdd()
        }}
      >
        <Plus size="sm" />
      </Button>
      <div />
    </div>
  )
}
