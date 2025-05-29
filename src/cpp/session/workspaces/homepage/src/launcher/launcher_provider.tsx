import { createContext, useContext, useMemo, type JSX, type PropsWithChildren } from "react"
import LauncherClient from "./launcher_client"
import { ApiClient } from "@/lib/api/api_client"
import { useApiClient } from "@/lib/api/api_client_provider"
import { useCredentials } from "@/credentials/credentials_provider"

export const LauncherContext = createContext(new LauncherClient(new ApiClient()))

export const LauncherProvider = ({ value, children }: PropsWithChildren<{ value?: LauncherClient }>): JSX.Element => {
  const apiClient = useApiClient()
  const credentials = useCredentials()

  const launcherClient = useMemo(() => new LauncherClient(apiClient, credentials), [apiClient, credentials])

  return <LauncherContext.Provider value={value ?? launcherClient}>{children}</LauncherContext.Provider>
}

export function useLauncherClient() {
  return useContext(LauncherContext)
}
