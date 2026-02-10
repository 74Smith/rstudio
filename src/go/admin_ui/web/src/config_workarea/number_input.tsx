import { Input } from "@/components/ui/input"
import { cn } from "@/lib/utils"
import { SpinnerButtons } from "@/components/ui/spinner_buttons"
import type { FieldSchemaType } from "@/lib/api"
import type { InputElementProps } from "./input"
import { useEffect, useState } from "react"

function sanitize(input: string, type: FieldSchemaType) {
  switch (type) {
    case "int":
      return input.replace(/[^0-9-]/g, "").trim()
    default:
      return input.replace(/[^0-9.-]/g, "").trim()
  }
}

function deserialize(value: string, type: FieldSchemaType): number | null {
  const newValue = type === "int" ? parseInt(value, 10) : parseFloat(value)
  if (isNaN(newValue)) {
    return null
  } else {
    return newValue
  }
}

function serialize(value?: number | null) {
  return value?.toString() ?? ""
}

export function NumberInput({ id, field, onChange, className, ...props }: InputElementProps<number | null>) {
  const schema = field.schema
  const valueProp = field.value as number | null
  const [value, setVal] = useState<string>(serialize(valueProp))

  // When the `value` prop changes, update the component if it substantially
  // changes the value.
  useEffect(() => {
    const current = deserialize(value, field.schema.type)
    if (current !== valueProp) {
      setVal(serialize(valueProp))
    }
  }, [valueProp, field.schema.type])

  const handleOnChange = (e: React.ChangeEvent<HTMLInputElement>) => {
    const newValue = e.target.value
    // Sanitize input and update internal state.
    const sanitized = sanitize(newValue, field.schema.type)
    setVal(sanitized)

    // Propagate change
    const deserialized = deserialize(newValue, field.schema.type)
    onChange?.(deserialized)
  }

  const handleOnIncrement = (delta: number) => {
    // Noop if there is no `onChange` prop
    if (!onChange) {
      return
    }

    // If the current value is null, default to 0
    const current = deserialize(value, field.schema.type) ?? 0

    // Increment
    const adjusted = current + delta

    // Perform callback
    onChange(adjusted)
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

  const hasError = field.errors.length > 0

  return (
    <div className="relative">
      <Input
        id={id}
        type="text"
        value={value}
        onChange={handleOnChange}
        onKeyDown={handleKeyDown}
        placeholder={(schema.default as string | undefined) ?? ""}
        className={cn(
          "group-hover:border-input",
          hasError && "border-error group-hover:border-error outline-error focus-visible:ring-error",
          className
        )}
        role="spinbutton"
        {...props}
      />
      <div
        data-testid="spinner-buttons"
        className="absolute bottom-0 right-0 top-0 flex items-center justify-center opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100"
      >
        <SpinnerButtons
          controls={id}
          onIncrement={handleOnIncrement}
          fieldName={field.schema.name}
          className="flex-1"
        />
      </div>
    </div>
  )
}
