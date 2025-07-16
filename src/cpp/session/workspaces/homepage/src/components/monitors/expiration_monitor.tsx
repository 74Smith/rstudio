import { useSessionLastSeen } from "@/lib/api/queries"

export const ExpirationMonitor = () => {
  useSessionLastSeen()

  return null
}
