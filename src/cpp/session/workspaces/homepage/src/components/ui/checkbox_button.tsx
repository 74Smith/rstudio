import { useId } from "react"
import { Checkbox } from "./checkbox"
import { Label } from "./label"
import { cn } from "@/lib/utils"

export interface CheckboxButtonProps extends React.HTMLProps<HTMLDivElement> {
  disabled?: boolean
  checked?: boolean
  onCheckedChange?: (checked: boolean) => void
}

export function CheckboxButton({
  className,
  disabled,
  checked,
  onCheckedChange,
  children,
  id: idProp,
  ...props
}: CheckboxButtonProps) {
  const randId = useId()
  const id = idProp ?? randId
  return (
    <div
      role="button"
      id={id}
      {...props}
      className={cn(
        "flex h-9 items-center justify-center gap-2 rounded-sm border border-secondary px-2",
        disabled && "pointer-events-none opacity-50",
        checked && "border-primary bg-primary/10",
        className
      )}
    >
      <Checkbox
        checked={checked}
        disabled={disabled}
        id={`${id}-checkbox`}
        onCheckedChange={(checked) => {
          if (typeof checked !== "boolean") {
            return
          }
          onCheckedChange?.(checked)
        }}
      />
      <Label htmlFor={`${id}-checkbox`} className="pointer-events-none mb-0">
        {children}
      </Label>
    </div>
  )
}
