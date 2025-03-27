import type { ValidationError } from "@/lib/api"
import { DraftField } from "@/lib/utils"

export interface InputProps<T = string> {
  field: DraftField
  onChange?: (value: T | null) => void
  errorLevel?: ValidationError["level"]
}

export type InputElementProps<T = string> = Omit<React.HTMLProps<HTMLInputElement>, "value" | "onChange"> &
  InputProps<T>
