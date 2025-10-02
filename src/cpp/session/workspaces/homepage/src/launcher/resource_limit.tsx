import React, { useContext, useEffect, useMemo, useState } from "react"
import { resourceUnits, idName, fieldName, validateInput } from "./launcher_client"
import { LauncherContext } from "./launcher_context"
import type { ResourceLimit } from "@/lib/api/launcher_types"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"

function resetHint(maxValue?: string, units?: string) {
  // show hint if no error
  if (typeof maxValue === "string" && typeof units === "string") {
    // Show the maximum value as the hint if we know it
    return `Maximum ${maxValue} ${units}`
  } else {
    // If we don't have a max, hide the hint for now
    return ""
  }
}

export function ResourceLimitField({
  type,
  value: propValue,
  defaultValue,
  maxValue,
  disabled
}: ResourceLimit & { disabled?: boolean }) {
  const launcherClient = useContext(LauncherContext)

  const id = `rstudio_label_${idName(type)}`

  const units = useMemo(() => {
    return resourceUnits(type)
  }, [type])

  const [error, setError] = useState("")
  const [hint, setHint] = useState(resetHint(maxValue, units))

  const [value, setValue] = useState(propValue ?? defaultValue ?? "")

  const name = useMemo(() => {
    const formatted = fieldName(type)
    if (!units) {
      return formatted
    }
    return `${formatted}${formatted !== units ? ` (${units})` : ""}`
  }, [type, units])

  useEffect(() => {
    const error = validateInput(type, propValue ?? defaultValue, maxValue, units)
    if (error) {
      setError(error)
      setHint("")
      return
    }
    setValue(propValue ?? defaultValue ?? "")
    setHint(resetHint(maxValue, units))
  }, [type, propValue, defaultValue, maxValue, units])

  const onInput = (evt: React.FormEvent<HTMLInputElement>) => {
    setValue(evt.currentTarget.value)
  }

  const onBlur = () => {
    const error = launcherClient.setResourceLimit(type, value)

    setError(error ?? "")

    if (error) {
      // clear hint on error
      setHint("")
      return
    }

    setHint(resetHint(maxValue, units))
  }

  return (
    <>
      <Label htmlFor={id} className="mb-2">
        {name}
      </Label>
      {disabled ? (
        <Input disabled id={id} value={value} />
      ) : (
        <Input
          id={id}
          value={value}
          min={units ? 0 : undefined}
          max={maxValue}
          onInput={onInput}
          onBlur={onBlur}
          type={units ? "number" : "text"}
        />
      )}
      {hint && !disabled && <div className="text-sm opacity-80">{hint}</div>}
      {error && <div className="text-sm text-red-500">{error}</div>}
    </>
  )
}
