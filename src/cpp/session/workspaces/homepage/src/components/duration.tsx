import { useEffect, useState } from "react"
import { formatDuration } from "@/lib/date_fns"

/**
 * Show the duration between a start time and an optional end time. If there is no end time, it
 * will use the current time. The duration count up and be updated every second.
 */
export const TimerComponent = ({
  start,
  end,
  direction
}: { start: number; end?: number; direction: "up" } | { start?: number; end: number; direction: "down" }) => {
  const [now, setNow] = useState(Date.now())
  const duration = direction === "up" ? Math.abs((end ?? now) - start) : Math.abs((start ?? now) - end)

  useEffect(() => {
    const interval = setInterval(() => setNow(Date.now()), 1_000)
    return () => clearInterval(interval)
  }, [])

  return <>{formatDuration(duration)}</>
}

export const CountupComponent = ({ start, end }: { start: number; end?: number }) => {
  return <TimerComponent start={start} end={end} direction="up" />
}

export const CountdownComponent = ({ start, end }: { start?: number; end: number }) => {
  return <TimerComponent start={start} end={end} direction="down" />
}
