import { useEffect, useState } from "react"
import { useExpirationData } from "@/lib/api/expiration_store"
import { cn } from "@/lib/utils"
import { formatExpiration } from "@/lib/date_fns"

export interface SessionExpirationTimerProps {
  sessionId?: string
  className?: string
}

export function SessionExpirationTimer({ sessionId, className }: SessionExpirationTimerProps) {
  const expirationData = useExpirationData(sessionId)

  const t15 = 1000 * 60 * 15

  const remaining = useSessionExpirationCounter(sessionId)
  const expiring = remaining <= 0

  const percent = expiring ? 100 : Math.round((remaining / Math.min(expirationData?.timeout ?? t15, t15)) * 100)

  return typeof expirationData?.expirationTime === "number" ? (
    <div className={cn(className, expiring && "animate-pulse")}>
      <svg
        xmlns="http://www.w3.org/2000/svg"
        viewBox="0 0 24 24"
        fill="none"
        stroke={expiring ? "var(--color-destructive)" : "var(--color-yellow-500)"}
        strokeWidth="3"
        strokeLinecap="round"
        strokeLinejoin="round"
        className="lucide lucide-circle-alert-icon lucide-circle-alertLt"
      >
        <circle pathLength={100} opacity={0.2} cx="12" cy="12" r="10" />
        <circle
          pathLength={100}
          style={{
            strokeDasharray: `${percent.toString(10)} ${(100 - percent).toString(10)}`,
            strokeDashoffset: "-25",
            transition: "stroke-dasharray 300ms var(--ease-out)"
          }}
          cx="12"
          cy="12"
          r="10"
        />
        <path
          d={expiring ? "M12 8L12 12M12 16L12.01 16" : "M12 6L12 12M12 12L16 14"}
          style={{ transition: "d 300ms var(--ease-out)" }}
        />
      </svg>
    </div>
  ) : null
}

export function useSessionExpirationCounter(sessionId?: string) {
  const expirationData = useExpirationData(sessionId)

  const t15 = 1000 * 60 * 15
  const [remaining, setRemaining] = useState(
    expirationData?.expirationTime
      ? expirationData.expirationTime - Date.now()
      : Math.min(t15, expirationData?.timeout ?? t15)
  )

  useEffect(() => {
    const interval = setInterval(() => {
      if (typeof expirationData?.expirationTime === "undefined") {
        return
      }
      const remaining = Math.max(0, expirationData.expirationTime - Date.now())
      setRemaining(remaining)
    }, 1_000)
    return () => clearInterval(interval)
  }, [expirationData])

  return remaining
}

export function SessionExpirationTooltip({ sessionId }: { sessionId?: string }) {
  const remaining = useSessionExpirationCounter(sessionId)
  return <span>Expires {`${remaining > 0 ? "in" : ""} ${formatExpiration(remaining)}`}</span>
}
