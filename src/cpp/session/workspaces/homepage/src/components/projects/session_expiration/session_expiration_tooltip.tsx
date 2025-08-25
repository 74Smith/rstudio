import { useSessionExpirationCounter } from "./use_session_expiration_counter"
import { formatExpiration } from "@/lib/date_fns"

export function SessionExpirationTooltip({ sessionId }: { sessionId?: string }) {
  const remaining = useSessionExpirationCounter(sessionId)
  return <span>Expires {`${remaining > 0 ? "in" : ""} ${formatExpiration(remaining)}`}</span>
}
