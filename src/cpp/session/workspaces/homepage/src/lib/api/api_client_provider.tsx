import { type JSX, type PropsWithChildren, createContext, useContext } from "react"
import { CLEAR_POSITRON_DB_ON_LOGOUT, CLEAR_VSCODE_DB_ON_LOGOUT } from "../constants"
import { clearDatabasesWithPrefix } from "./code_oss_db"
import { env } from "@/env"
import { ApiClient, ROOT } from "@/lib/api"

const apiClient = new ApiClient({
  csrfToken: window.workbench?.csrfToken ?? env.PUBLIC_CSRF_TOKEN,
  onUnauthorized: async () => {
    // nice to have
    // the login screen also does this check and operation
    // both storage items are always set to either "true" or "false" when the homepage loads
    // so they will never be null
    if (localStorage.getItem(CLEAR_VSCODE_DB_ON_LOGOUT) === "true") {
      await clearDatabasesWithPrefix("vscode-web")
    }
    if (localStorage.getItem(CLEAR_POSITRON_DB_ON_LOGOUT) === "true") {
      await clearDatabasesWithPrefix("positron-web")
    }

    // Build the redirect path
    const path = env.PUBLIC_AUTH_SIGN_IN_PATH
    const logout = new URL(path, ROOT)
    logout.searchParams.set("appUri", window.location.pathname)
    window.location.assign(logout)
  }
})

export const ApiClientContext = createContext(apiClient)

export const ApiClientProvider = ({ value, children }: PropsWithChildren<{ value?: ApiClient }>): JSX.Element => {
  return <ApiClientContext.Provider value={value ?? apiClient}>{children}</ApiClientContext.Provider>
}

export function useApiClient() {
  return useContext(ApiClientContext)
}
