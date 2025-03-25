import type { FieldSchema, FieldSchemaType, ValidationError } from "@/lib/api"
import { DraftField } from "@/lib/utils"

export interface InputProps<T = string> {
  type?: FieldSchemaType
  value?: T
  field?: DraftField
  onChange?: (value: T | null) => void
  errorLevel?: ValidationError["level"]
  schema: FieldSchema
}

export type InputElementProps<T = string> = Omit<React.HTMLProps<HTMLInputElement>, "value" | "onChange"> &
  InputProps<T>
