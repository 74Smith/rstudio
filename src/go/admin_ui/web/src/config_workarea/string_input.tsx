import { Input } from "@/components/ui/input"
import { cn } from "@/lib/utils"
import { InputElementProps } from "./input"

import { Pencil } from "@/icons/pencil"
import { useState } from "react"
import { Button } from "@/components/ui/button"
import { EyeIcon, EyeOffIcon } from "lucide-react"

function sanitize(input: string) {
  return input.replace(/[\n\r]/g, "")
}

export function StringInput({
  name,
  id,
  field,
  onChange,
  disabled,
  className,
  ...props
}: InputElementProps<string | null>) {
  const value = field.value as string | null
  const schema = field.schema

  const hasPlainTextToggle = field.schema.secure === true // this must be the boolean `true`
  const [plainText, setPlainText] = useState(!field.schema.secure)

  const handleOnChange = (value: string) => {
    const sanitized = sanitize(value)
    // Treat an empty string like a `null` value.
    if (sanitized === "") {
      onChange?.(null)
    } else {
      onChange?.(sanitized)
    }
  }

  /**
   * On blur, trim the input
   */
  const handleOnBlur = () => {
    if (!value) {
      return
    }

    const trimmed = value.trim()
    if (trimmed !== value) {
      onChange?.(trimmed)
    }
  }

  const handlePlainTextToggle = () => {
    setPlainText(!plainText)
  }

  const handleOnLeave = () => {
    if (!hasPlainTextToggle) {
      return
    }
    setPlainText(false)
  }

  const handleOnParentBlur = (evt: React.FocusEvent) => {
    if (!hasPlainTextToggle) {
      return
    }
    // have to check to see whether the related target is inside
    // to prevent child blur events from being considered
    if (evt.currentTarget.contains(evt.relatedTarget)) {
      return
    }
    setPlainText(false)
  }

  const hasError = field.errors.length > 0

  return (
    <div className="relative" onMouseLeave={handleOnLeave} onBlur={handleOnParentBlur}>
      <Input
        type={plainText ? "text" : "password"}
        id={id}
        name={name}
        value={value ?? ""}
        onChange={(e) => {
          handleOnChange(e.target.value)
        }}
        onBlur={handleOnBlur}
        placeholder={plainText ? ((schema.default as string | undefined) ?? "") : ""}
        disabled={disabled}
        className={cn(
          "group-hover:border-input",
          hasError && "border-error group-hover:border-error outline-error focus-visible:ring-error",
          className
        )}
        role="textbox"
        {...props}
      />
      <div className="pointer-events-none absolute bottom-0 right-0 top-0 flex items-center justify-center opacity-0 focus:opacity-100 group-hover:opacity-100 peer-focus:opacity-100">
        {hasPlainTextToggle && (
          <Button
            variant="fieldControl"
            size="icon"
            onClick={handlePlainTextToggle}
            className="pointer-events-auto"
            title={plainText ? "Hide plain text" : "Show plain text"}
            aria-pressed={plainText}
            aria-label={plainText ? "Hide plain text" : "Show plain text"}
            aria-controls={id}
          >
            {plainText ? <EyeOffIcon /> : <EyeIcon />}
          </Button>
        )}
        <Pencil />
      </div>
    </div>
  )
}
