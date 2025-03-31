import { useMemo, useState } from "react"
import { Input } from "@/components/ui/input"
import { cn } from "@/lib/utils"
import { InputElementProps } from "./input"

import { Minus } from "@/icons/minus"
import { Plus } from "@/icons/plus"
import { Button } from "@/components/ui/button"
import { z } from "zod"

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
  const schema = field.schema

  const values = useMemo(() => {
    if (!propValues || propValues.length === 0) {
      // Validate schema default has at least 1 string in it
      const defualtSchema = z.array(z.string()).min(1)
      const defaultValue = defualtSchema.safeParse(schema.default).data ?? [""]
      return defaultValue
    }
    return propValues
  }, [propValues, schema])

  const handleOnChange = (index: number, newValue: string) => {
    const sanitized = sanitize(newValue)
    onChange?.(values.toSpliced(index, 1, sanitized))
  }

  const handleOnAdd = () => {
    onChange?.(values.concat(""))
    setFocusLast(true)
  }

  const handleOnRemove = (index: number) => {
    onChange?.(values.toSpliced(index, 1))
  }

  const hasError = (field.errors?.length ?? 0) > 0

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
