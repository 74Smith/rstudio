import { sortErrors, type ValidationError } from "@/lib/api"
import { cn } from "@/lib/utils"

export interface ErrorsProps extends React.HTMLAttributes<HTMLDivElement> {
  errors: ValidationError[]
}

export const errorColors = {
  error: "text-error",
  warning: "text-warning",
  info: "text-info"
} as const

export const errorBorders = {
  error: "border-error border-2",
  warning: "border-warning border-2",
  info: "border-info border-2"
} as const

export const errorBackgrounds = {
  error: "bg-error/10",
  warning: "bg-warning/10",
  info: "bg-info/10"
} as const

export function Errors({ errors, className, ...props }: ErrorsProps) {
  const sorted = sortErrors(errors).filter((err) => err.type !== "version_mismatch")

  return (
    sorted.length > 0 && (
      <div {...props} className={cn("px-3 pb-2 text-sm", className)}>
        {sorted.map((error, i) => (
          <div key={i} data-level={error.level} className={errorColors[error.level]}>
            {error.message}
          </div>
        ))}
      </div>
    )
  )
}
