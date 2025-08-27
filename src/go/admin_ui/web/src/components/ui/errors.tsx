import { sortErrors, type ValidationError } from "@/lib/api"
import { cn } from "@/lib/utils"

const errorColors = {
  error: "text-error",
  warning: "text-warning",
  info: "text-info"
} as const

export interface ErrorsProps extends React.HTMLAttributes<HTMLDivElement> {
  errors: ValidationError[]
}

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
