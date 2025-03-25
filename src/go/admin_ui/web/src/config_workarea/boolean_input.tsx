import { SwitchTri } from "@/components/ui/switch_tri"
import { cn } from "@/lib/utils"
import { InputElementProps } from "./input"

export function BooleanInput({
  name,
  field,
  id,
  value,
  onChange,
  disabled,
  className
}: InputElementProps<boolean | null | undefined>) {
  const hasError = (field?.errors?.length ?? 0) > 0
  return (
    <SwitchTri
      id={id}
      name={name}
      checked={value === null ? undefined : value}
      variant={field?.value === true ? "checked" : field?.value === false ? "unchecked" : "unset"}
      errors={hasError}
      onCheckedChange={onChange}
      disabled={disabled}
      className={cn("ml-3", className)}
    />
  )
}
