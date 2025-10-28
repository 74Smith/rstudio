import type { ValidationError } from "@/lib/api"
import { DraftField } from "@/lib/utils"

export type InputElementProps<T = string, E = HTMLInputElement> = {
  field: DraftField
  onChange?: (value: T | null) => void
  errorLevel?: ValidationError["level"]
} & Omit<React.HTMLProps<E>, "value" | "onChange">
