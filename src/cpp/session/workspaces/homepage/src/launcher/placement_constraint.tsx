import { idName } from "./utils"
import { useLauncherStore } from "./launcher_store"
import { Select, SelectTrigger, SelectValue, SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"
import { isDefined } from "@/lib/utils"

export interface PlacementConstraintFieldProps {
  name: string
  value?: string
  options: string[]
  disabled?: boolean
}

export function PlacementConstraintField({ name, value, options, disabled }: PlacementConstraintFieldProps) {
  const id = `rstudio_label_${idName(name)}`

  const setPlacementConstraint = useLauncherStore((state) => state.setPlacementConstraint)
  const clearPlacementConstraint = useLauncherStore((state) => state.clearPlacementConstraint)

  const onChange = (value: string) => {
    if (value) {
      setPlacementConstraint({ name, value, options })
    } else {
      clearPlacementConstraint(name)
    }
  }

  return (
    <>
      <Label htmlFor={id} className="mb-2">
        {name}
      </Label>
      {disabled ? (
        <Input disabled id={id} value={value ?? ""} />
      ) : !options.length ? (
        <Input
          id={id}
          value={value ?? ""}
          onChange={(evt) => {
            onChange(evt.currentTarget.value)
          }}
        />
      ) : (
        <Select value={value} onValueChange={onChange}>
          <SelectTrigger id={id} className="w-full">
            <SelectValue placeholder="Default" />
          </SelectTrigger>
          <SelectContent>
            <SelectGroup>
              {options.filter(isDefined).map((value) => (
                <SelectItem key={value} value={value}>
                  {value}
                </SelectItem>
              ))}
            </SelectGroup>
          </SelectContent>
        </Select>
      )}
    </>
  )
}
