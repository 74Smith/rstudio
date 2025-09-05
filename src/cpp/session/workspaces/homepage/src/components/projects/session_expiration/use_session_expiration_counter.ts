import { useEffect, useState } from "react"
import { useExpirationData } from "@/lib/api/expiration_store"

export function useSessionExpirationCounter(sessionId?: string) {
  const expirationData = useExpirationData(sessionId)

  const t15 = 1000 * 60 * 15 // 15 minutes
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
