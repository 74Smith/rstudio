import { InputElementProps } from "./input"
import { SwitchTri } from "@/components/ui/switch_tri"

export function BooleanInput({
  name,
  id,
  value,
  onChange,
  disabled,
  className
}: InputElementProps<boolean | undefined>) {
  return (
    <SwitchTri
      id={id}
      name={name}
      checked={value}
      onCheckedChange={onChange}
      disabled={disabled}
      className={className}
    />
  )
}
