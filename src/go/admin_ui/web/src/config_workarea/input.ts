import type { FieldSchemaType, ValueError } from "@/lib/api"

export interface InputProps<T = string> {
  type?: FieldSchemaType
  value?: T
  onChange?: (value: T) => void
  errorLevel?: ValueError["level"]
}

export type InputElementProps<T = string> = Omit<React.HTMLProps<HTMLInputElement>, "value" | "onChange"> &
  InputProps<T>
