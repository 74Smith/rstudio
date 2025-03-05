import { sortErrors, type ValidationError } from "@/lib/api"
import { cn } from "@/lib/utils"

export interface ErrorsProps extends React.HTMLAttributes<HTMLDivElement> {
  errors: ValidationError[]
}

const errorColors = {
  error: "text-error",
  warning: "text-warning",
  info: "text-info"
}

export function Errors({ errors, className, ...props }: ErrorsProps) {
  const sorted = sortErrors(errors)

  return (
    sorted.length > 0 && (
      <div {...props} className={cn("p-2 pt-1", className)}>
        {sorted.map((error, i) => (
          <div key={i} data-level={error.level} className={errorColors[error.level]}>
            {error.message}
          </div>
        ))}
      </div>
    )
  )
}
