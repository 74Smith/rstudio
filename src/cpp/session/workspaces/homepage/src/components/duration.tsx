import { useEffect, useState } from "react"
import { formatDuration } from "@/lib/date_fns"

/**
 * Show the duration between a start time and an optional end time. If there is no end time, it
 * will use the current time. The duration count up and be updated every second.
 */
export const DurationComponent = ({ start, end }: { start: number; end?: number }) => {
  const [now, setNow] = useState(Date.now())
  const duration = Math.abs((end ?? now) - start)

  useEffect(() => {
    const interval = setInterval(() => setNow(Date.now()), 1_000)
    return () => clearInterval(interval)
  }, [])

  return <>{formatDuration(duration)}</>
}
