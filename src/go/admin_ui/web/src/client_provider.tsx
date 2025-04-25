import { ApiClient } from "@/lib/api"
import { Client } from "@/lib/client"
import { store } from "@/lib/store"
import { JSX, PropsWithChildren, createContext, useContext } from "react"
import { callIfHasBeenNSeconds } from "./lib/utils"
import { env } from "@/env"

declare global {
  interface Window {
    client: Client
  }
}

const apiClient = new ApiClient({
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

const client = new Client(apiClient, store)
if (import.meta.env.DEV) {
  window.client = client
}

export const ClientContext = createContext(client)

export const ClientProvider = ({ value, children }: PropsWithChildren<{ value?: Client }>): JSX.Element => {
  return <ClientContext.Provider value={value ?? client}>{children}</ClientContext.Provider>
}

export function useClient() {
  return useContext(ClientContext)
}
