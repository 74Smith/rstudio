import { useContext, useEffect, useId, useState } from "react"
import { idName } from "./launcher_client"
import { LauncherContext } from "./launcher_context"
import { Select, SelectTrigger, SelectValue, SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"
import { isDefined } from "@/lib/utils"

export interface PlacementConstraintFieldProps {
  name: string
  value?: string
  values: (string | undefined)[]
  disabled?: boolean
}

export function PlacementConstraintField({ name, value: propValue, values, disabled }: PlacementConstraintFieldProps) {
  const id = `rstudio_label_${idName(name)}`

  const launcherClient = useContext(LauncherContext)

  const [value, setValue] = useState(propValue ?? "")

  const clearValue = useId()

  useEffect(() => {
    if (typeof propValue === "undefined") {
      return
    }
    setValue(propValue === "" ? clearValue : propValue)
  }, [propValue, clearValue])

  const onChange = (value: string) => {
    launcherClient.setPlacementConstraint(name, value === clearValue ? "" : value)
  }

  return (
    <>
      <Label htmlFor={id} className="mb-2">
        {name}
      </Label>
      {disabled ? (
        <Input disabled id={id} value={value} />
      ) : !values.length ? (
        <Input
          id={id}
          value={value}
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
              <SelectItem value={clearValue}>Default</SelectItem>
              {values.filter(isDefined).map((value) => (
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
