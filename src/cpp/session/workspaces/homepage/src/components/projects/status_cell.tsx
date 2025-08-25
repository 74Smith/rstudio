import { MessageCircleWarningIcon } from "lucide-react"
import { StatusIndicator } from "../status_indicator"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { SessionExpirationTimer } from "./session_expiration/session_expiration_timer"
import { SessionExpirationTooltip } from "./session_expiration/session_expiration_tooltip"
import { useExpirationStore } from "@/lib/api/expiration_store"
import type { StatusColor } from "@/lib/status"

export interface SessionStatusCellProps {
  name: string
  title: string
  description: string
  color: StatusColor
  decoration?: string
}

export function SessionStatusCell({
  id,
  name,
  title,
  description,
  color,
  decoration
}: SessionStatusCellProps & { id: string }) {
  const expirations = useExpirationStore((state) => state.expirations)

  if (description !== "") {
    const expiration = expirations.get(id)
    return (
      <TooltipProvider>
        <Tooltip delayDuration={700}>
          <TooltipTrigger className="flex items-center gap-2">
            <StatusIndicator title={title} color={color} dot={!expiration || name !== "running"}>
              {!!expiration && name === "running" && (
                <SessionExpirationTimer className="-ml-[] mr-1 size-4" sessionId={id} />
              )}
            </StatusIndicator>
            {decoration === "warning" && <MessageCircleWarningIcon size="1rem" style={{ stroke: `var(--${color})` }} />}
          </TooltipTrigger>
          <TooltipContent>
            <div>{description}</div>
            {!!expiration && (
              <div>
                <SessionExpirationTooltip sessionId={id} />
              </div>
            )}
          </TooltipContent>
        </Tooltip>
      </TooltipProvider>
    )
  } else {
    return <StatusIndicator title={title} color={color} />
  }
}
