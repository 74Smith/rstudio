import type { ValidationError } from "@/lib/api"
import { DraftField } from "@/lib/utils"

export type InputElementProps<T = string> = {
  field: DraftField
  onChange?: (value: T | null) => void
  errorLevel?: ValidationError["level"]
} & Omit<React.HTMLProps<HTMLInputElement>, "value" | "onChange">
