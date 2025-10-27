import { SwitchTri } from "@/components/ui/switch_tri"
import { cn } from "@/lib/utils"
import { InputElementProps } from "./input"

export function BooleanInput({ name, field, id, onChange, disabled, className }: InputElementProps<boolean | null>) {
  const value = field.value as boolean | null
  const hasError = field.errors.length > 0
  return (
    <SwitchTri
      id={id}
      name={name}
      checked={value ?? undefined}
      variant={field.value === true ? "checked" : field.value === false ? "unchecked" : "unset"}
      errors={hasError}
      onCheckedChange={onChange}
      disabled={disabled}
      className={cn("ml-3", className)}
      data-testid="input"
      data-type="boolean"
    />
  )
}
