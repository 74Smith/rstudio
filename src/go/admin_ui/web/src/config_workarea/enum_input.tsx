import { InputElementProps } from "./input"

import { Select, SelectContent, SelectGroup, SelectItem, SelectValue, SelectTrigger } from "@/components/ui/select"
import { cn } from "@/lib/utils"
import { useId } from "react"

export function EnumInput({
  name,
  id,
  field,
  onChange,
  disabled,
  className
}: InputElementProps<string | null, HTMLButtonElement>) {
  const clearValue = useId()
  const value = (field.value as string | null) ?? clearValue
  const schema = field.schema

  // I know what I'm doing
  // eslint-disable-next-line @typescript-eslint/prefer-nullish-coalescing
  const dflt = (schema.default as string | null) || "Unset"

  const options = schema.constraints?.inList ?? []

  const handleOnChange = (value: string) => {
    if (!value || value === clearValue) {
      onChange?.(null)
    } else {
      onChange?.(value)
    }
  }

  return (
    <div className="relative">
      <Select value={value} onValueChange={handleOnChange} disabled={disabled}>
        <SelectTrigger className={cn(className, "w-full")} name={name} id={id}>
          <SelectValue placeholder={dflt} aria-label={value === clearValue ? dflt : value}>
            <span className={value === clearValue ? "text-muted-foreground" : ""}>
              {value === clearValue ? dflt : value}
            </span>
          </SelectValue>
        </SelectTrigger>
        <SelectContent>
          <SelectGroup>
            {options.map((option) => (
              <SelectItem key={option} value={option}>
                {option}
              </SelectItem>
            ))}
          </SelectGroup>
        </SelectContent>
      </Select>
    </div>
  )
}
