import { createContext, useContext } from "react"
import { Client } from "./lib/client"
import { ApiClient } from "./lib/api/api_client"
import { env } from "./env"
import { callIfHasBeenNSeconds } from "./lib/utils"
import { store } from "./lib/store"

export const apiClient = new ApiClient({
  onUnauthorized: () => {
    // Build the redirect path
    const path = env.PUBLIC_AUTH_SIGN_IN_PATH
    const appUri = encodeURIComponent(window.location.pathname)
    if (path) {
      // Add guard to ensure we do not create an infinite loop redirecting
      callIfHasBeenNSeconds("reload", 5, () => {
        window.location.href = `${path}?appUri=${appUri}`
      })
    }
  }
})

export const client = new Client(apiClient, store)

declare global {
  interface Window {
    client: Client
  }
}

if (import.meta.env.DEV) {
  window.client = client
}

export const ClientContext = createContext(client)

export function useClient() {
  return useContext(ClientContext)
}
