import { ChevronDownIcon, ChevronUpIcon } from "lucide-react"
import React from "react"
import { Errors } from "@/components/errors"
import { Button } from "@/components/ui/button"
import { Card, CardContent, CardFooter } from "@/components/ui/card"
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from "@/components/ui/collapsible"
import { useCollapsibleStore } from "@/lib/collapsible"
import { cn } from "@/lib/utils"

export interface ProviderSectionProps {
  title: string
  logo: React.ReactNode
  actions?: React.ReactNode
  id: string
  disabled: boolean
  error?: string
  clearError?: () => void
}

export function ProviderSection({
  title,
  logo,
  actions,
  id,
  disabled,
  children,
  error,
  clearError
}: React.PropsWithChildren<ProviderSectionProps>) {
  const collapsedIds = useCollapsibleStore((state) => state.ids)
  const expanded = !collapsedIds.includes(id)
  const setCollapsed = useCollapsibleStore((state) => state.setCollapsed)

  const onClick = () => {
    setCollapsed(id, expanded)
  }

  return (
    <div className={cn(disabled && "pointer-events-none opacity-50")}>
      <Collapsible open={expanded || disabled}>
        <div className="mb-1 flex items-center">
          {logo}
          <h3 className="ml-2 flex-1 text-xl font-bold">{title}</h3>
          {actions}
          <CollapsibleTrigger
            onClick={onClick}
            title={`${expanded ? "Collapse" : "Expand"} ${title} controls`}
            aria-label={`${expanded ? "Collapse" : "Expand"} ${title} controls`}
            aria-controls={id}
            asChild
          >
            <Button variant="ghost">{expanded ? <ChevronUpIcon /> : <ChevronDownIcon />}</Button>
          </CollapsibleTrigger>
        </div>
        <CollapsibleContent id={id} variant="animated" className="rounded-md">
          <Card className="p-2" aria-disabled={disabled}>
            <CardContent className="p-2">{children}</CardContent>
            {error && (
              <CardFooter className="p-2">
                <Errors onClear={clearError} error={error} className="w-full p-2" />
              </CardFooter>
            )}
          </Card>
        </CollapsibleContent>
      </Collapsible>
    </div>
  )
}
