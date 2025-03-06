import { Input } from "@/components/ui/input"
import { Icon } from "@/components/ui/icon"
import pencil from "@/icons/pencil.svg?no-inline"
import { cn } from "@/lib/utils"
import { InputElementProps } from "./input"

function sanitize(input: string) {
  return input.replace(/[\n\r]/g, "")
}

export function StringInput({ name, id, value, onChange, disabled, className, schema, ...props }: InputElementProps) {
  const handleOnChange = (value: string) => {
    const sanitized = sanitize(value)
    onChange?.(sanitized)
  }

  return (
    <div className="relative">
      <Input
        type="text"
        id={id}
        name={name}
        value={value === undefined ? undefined : (value ?? "")}
        onChange={(e) => {
          handleOnChange(e.target.value)
        }}
        placeholder={(schema?.default as string | undefined) ?? ""}
        disabled={disabled}
        className={cn("group-hover:border-input peer", className)}
        role="textbox"
        {...props}
      />
      <div className="pointer-events-none absolute bottom-0 right-0 top-0 flex items-center justify-center opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100">
        <Icon url={pencil} gid="pencil" className="fill-current stroke-none" />
      </div>
    </div>
  )
}
