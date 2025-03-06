import { useMemo, useState } from "react"
import { Input } from "@/components/ui/input"
import { Icon } from "@/components/ui/icon"
import { cn } from "@/lib/utils"
import { InputElementProps } from "./input"

import minus from "@/icons/minus.svg?no-inline"
import plus from "@/icons/plus.svg?no-inline"
import { Button } from "@/components/ui/button"

function sanitize(input: string) {
  return input.replace(/[\n\r,]/g, "")
}

export function StringListInput({
  name,
  id,
  value: propValues,
  onChange,
  disabled,
  className,
  schema,
  ...props
}: InputElementProps<string[]>) {
  const [focusLast, setFocusLast] = useState(false)

  const values = useMemo(() => {
    if (!propValues) {
      return (schema?.default as string[] | undefined) ?? [""]
    } else if (propValues.length === 0) {
      return [""]
    }
    return propValues
  }, [propValues])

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

  return (
    <div className={cn("relative", className)} {...props}>
      {values.map((value, index) => (
        <div key={index} className="relative">
          <Input
            className="group-hover:border-input peer mb-1"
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
              aria-label={`Remove item ${(index + 1).toString()}`}
              className="absolute right-0 top-0 size-9 opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100"
              disabled={disabled}
              onClick={() => {
                handleOnRemove(index)
              }}
            >
              <Icon url={minus} gid="minus" />
            </Button>
          )}
        </div>
      ))}
      <Button
        variant="fieldControl"
        aria-label="Add item"
        disabled={disabled}
        onClick={() => {
          handleOnAdd()
        }}
      >
        <Icon url={plus} gid="plus" />
      </Button>
      <div />
    </div>
  )
}
