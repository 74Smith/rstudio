import { useContext } from "react"
import { ApiClientContext } from "./api_client_context"

export function useApiClient() {
  const context = useContext(ApiClientContext)
  if (context === undefined) throw new Error("useApiClient must be used within a ApiClientProvider")
  return context
}
