import { Input } from "@/components/ui/input"
import { cn } from "@/lib/utils"
import { SpinnerButtons } from "@/components/ui/spinner_buttons"
import type { FieldSchemaType } from "@/lib/api"
import type { InputElementProps } from "./input"

function sanitize(input: string, type?: FieldSchemaType) {
  switch (type) {
    case "int":
      return input.replace(/[^0-9-]/g, "").trim()
    default:
      return input.replace(/[^0-9.-]/g, "").trim()
  }
}

export function NumberInput({ id, type, value, onChange, className, schema, ...props }: InputElementProps) {
  const handleOnChange = (value: string) => {
    const sanitized = sanitize(value, type)
    onChange?.(sanitized)
  }

  const handleOnIncrement = (delta: number) => {
    // this should work even if the current value is empty, but "init" to zero on first input
    if (typeof value === "undefined" || !value) {
      onChange?.("0")
      return
    }

    // always parse float to handle both ints and floats
    const num = parseFloat(value) || 0
    const adjusted = num + delta
    // round to int if type is integer, otherwise keep the "original" float value
    const newValue = type === "int" ? Math.round(adjusted).toString() : adjusted.toString()
    onChange?.(newValue)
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

  return (
    <div className="relative">
      <Input
        id={id}
        type="text"
        value={value === undefined ? undefined : (value ?? "")}
        onChange={(e) => {
          handleOnChange(e.target.value)
        }}
        onKeyDown={handleKeyDown}
        placeholder={(schema?.default as string | undefined) ?? ""}
        className={cn("group-hover:border-input peer", className)}
        role="spinbutton"
        {...props}
      />
      <div className="absolute bottom-0 right-0 top-0 flex items-center justify-center opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100">
        <SpinnerButtons controls={id} onIncrement={handleOnIncrement} className="flex-1" />
      </div>
    </div>
  )
}
