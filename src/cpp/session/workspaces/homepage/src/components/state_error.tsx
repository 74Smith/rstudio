import { Redo2Icon, TriangleAlertIcon } from "lucide-react"
import { Button } from "./ui/button"

export function StateError({
  description,
  title = "Error",
  refetch
}: {
  description: string
  title?: string | boolean
  refetch?: () => Promise<unknown>
}) {
  return (
    <div className="flex min-h-64 items-center justify-center">
      <div className="text-center">
        {title && (
          <div className="flex flex-row items-center justify-center gap-1">
            <TriangleAlertIcon className="size-5" aria-hidden="true" />
            <h3 className="text-sm font-semibold">{title}</h3>
          </div>
        )}
        <p className="mt-1 text-sm text-muted-foreground">{description}</p>
        {refetch && (
          <div className="mt-6">
            <Button data-testid="retry-button" onClick={refetch}>
              <Redo2Icon aria-hidden="true" className="mr-1.5 -ml-0.5 size-5" />
              Retry
            </Button>
          </div>
        )}
      </div>
    </div>
  )
}
