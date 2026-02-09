import { ChevronDownIcon, TriangleAlertIcon } from "lucide-react"
import { useState } from "react"
import { Card, CardContent, CardHeader, CardTitle } from "./ui/card"
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from "./ui/collapsible"
import { Button } from "./ui/button"
import type { ZodApiError, ZodRpcError } from "@/lib/api/schemas"
import { cn } from "@/lib/utils"

export function StateNoLauncher({ error }: { error?: null | ZodRpcError }) {
  // TODO: recursive type definition would make this unnecessary
  // but have to cast because we currently don't have that set up
  const details = error?.error.error as ZodApiError | undefined

  const [open, setOpen] = useState(false)
  return (
    <div className="flex justify-center">
      <div className="text-center">
        <div>
          <Card className="relative my-6 w-[calc(100vw-4rem)]">
            <Collapsible open={open} onOpenChange={setOpen}>
              {error && (
                <CollapsibleTrigger asChild>
                  <Button
                    variant="ghost"
                    size="icon"
                    className="absolute top-2 right-2"
                    aria-label={open ? "Collapse launcher error details" : "Expand launcher error details"}
                    title={open ? "Collapse launcher error details" : "Expand launcher error details"}
                  >
                    <ChevronDownIcon className={cn("transition-transform", open && "rotate-180")} />
                  </Button>
                </CollapsibleTrigger>
              )}
              <CardContent>
                <CardHeader>
                  <CardTitle>
                    <div className="flex flex-row items-center justify-center gap-1">
                      <TriangleAlertIcon className="size-5" aria-hidden="true" />
                      <h3 className="text-sm font-semibold">Unable to contact session launcher</h3>
                    </div>
                  </CardTitle>
                </CardHeader>
                <p className="mt-1 text-sm text-muted-foreground">
                  Workbench cannot start or join sessions, or start jobs. Contact your system administrator to resolve
                  this issue.
                </p>
                {error && (
                  <CollapsibleContent variant="animated" className="text-left">
                    <p className="mt-4">{error.error.message}</p>
                    {details?.message && (
                      <pre className="mt-4 overflow-auto pb-2 text-sm whitespace-pre-wrap">{details.message}</pre>
                    )}
                  </CollapsibleContent>
                )}
              </CardContent>
            </Collapsible>
          </Card>
        </div>
      </div>
    </div>
  )
}
