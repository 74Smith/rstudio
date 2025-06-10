import { env } from "@/env"
import { ApiClient } from "@/lib/api"
import { type JSX, type PropsWithChildren, createContext, useContext } from "react"

declare global {
  interface Window {
    workbench?: {
      csrfToken?: string
      root?: string
    }
  }
}

const apiClient = new ApiClient({
  csrfToken: window.workbench?.csrfToken ?? env.PUBLIC_CSRF_TOKEN,
  onUnauthorized: () => {
    // Build the redirect path
    const path = env.PUBLIC_AUTH_SIGN_IN_PATH
    const appUri = encodeURIComponent(window.location.pathname)
    if (path) {
      window.location.assign(`${path}?appUri=${appUri}`)
    }
  }
})

export const ApiClientContext = createContext(apiClient)

export const ApiClientProvider = ({ value, children }: PropsWithChildren<{ value?: ApiClient }>): JSX.Element => {
  return <ApiClientContext.Provider value={value ?? apiClient}>{children}</ApiClientContext.Provider>
}

export function useApiClient() {
  return useContext(ApiClientContext)
}
