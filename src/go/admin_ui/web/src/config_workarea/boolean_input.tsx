import { InputElementProps } from "./input"
import { SwitchTri } from "@/components/ui/switch_tri"

export function BooleanInput({
  name,
  id,
  value,
  onChange,
  disabled,
  className
}: InputElementProps<boolean | null | undefined>) {
  return (
    <SwitchTri
      id={id}
      name={name}
      checked={value === null ? undefined : value}
      onCheckedChange={onChange}
      disabled={disabled}
      className={className}
    />
  )
}
