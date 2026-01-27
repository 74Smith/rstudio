import React, { useEffect, useMemo, useState } from "react"
import { useLauncherStore } from "./launcher_store"
import {
  fieldName,
  formatNumber,
  idName,
  isResourceLimitDisabled,
  resourceUnits,
  unFormatNumber,
  validateInput
} from "./utils"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"
import type { ZodResourceLimit } from "@/lib/api/launcher_schemas"

function resetHint(maxValue?: string, units?: string) {
  // show hint if no error
  if (typeof maxValue === "string" && typeof units === "string") {
    // if maxValue is zero then just say "Unlimited"
    const max = Number(maxValue)
    if (max === 0) {
      return "Unlimited"
    }

    // if maxValue is less than 0, then show nothing
    if (max < 0) {
      return ""
    }

    // Show the maximum value as the hint if we know it
    return `Maximum ${formatNumber(maxValue, units) ?? maxValue} ${units}`
  } else {
    // If we don't have a max, hide the hint for now
    return ""
  }
}

export function ResourceLimitField({
  type,
  value: propValue,
  maxValue,
  disabled
}: ZodResourceLimit & { disabled?: boolean }) {
  const id = `rstudio_label_${idName(type)}`

  const units = useMemo(() => {
    return resourceUnits(type)
  }, [type])

  const setResourceLimit = useLauncherStore((state) => state.setResourceLimit)
  const clearResourceLimit = useLauncherStore((state) => state.clearResourceLimit)
  const isDisabledByMax = isResourceLimitDisabled({ maxValue })

  const [error, setError] = useState("")
  const [hint, setHint] = useState(resetHint(maxValue, units))

  const [value, setValue] = useState(formatNumber(propValue ?? "", units))

  const name = useMemo(() => {
    const formatted = fieldName(type)
    if (!units) {
      return formatted
    }
    return `${formatted}${formatted !== units ? ` (${units})` : ""}`
  }, [type, units])

  useEffect(() => {
    setValue(formatNumber(propValue ?? "", units))

    const error = validateInput(type, propValue, maxValue, units)
    setError(error ?? "")
    if (error) {
      setHint("")
      return
    }
    setHint(resetHint(maxValue, units))
  }, [type, propValue, maxValue, units])

  const onInput = (evt: React.FormEvent<HTMLInputElement>) => {
    setValue(evt.currentTarget.value)
  }

  const onBlur = () => {
    if (value) {
      setResourceLimit({
        type,
        value: unFormatNumber(value, units)
      })
    } else {
      clearResourceLimit(type)
    }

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
      {isDisabledByMax ? (
        <Input disabled id={id} placeholder="No limit" readOnly />
      ) : disabled ? (
        <Input disabled id={id} value={value} readOnly />
      ) : (
        <Input
          id={id}
          value={value}
          min={units ? 0 : undefined}
          max={formatNumber(maxValue, units)}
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
