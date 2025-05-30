import type { ZodModel } from "@/components/projects/utils"
import { useCredentials } from "@/credentials/credentials_provider"
import { ApiClient } from "@/lib/api/api_client"
import { useApiClient } from "@/lib/api/api_client_provider"
import { matchQuery, useQueryClient } from "@tanstack/react-query"
import { createContext, useContext, useEffect, useMemo, type JSX, type PropsWithChildren } from "react"
import LauncherClient from "./launcher_client"

declare global {
  interface Window {
    workbench?: {
      csrfToken?: string
    }
  }
}

export const LauncherContext = createContext(new LauncherClient(new ApiClient()))

export const LauncherProvider = ({ value, children }: PropsWithChildren<{ value?: LauncherClient }>): JSX.Element => {
  const queryClient = useQueryClient()
  const apiClient = useApiClient()
  const credentials = useCredentials()

  const launcherClient = useMemo(() => {
    const client = new LauncherClient(apiClient, credentials)

    // Initialize the launcher client with the model data if available
    const data = queryClient.getQueryData<ZodModel>(["model"])
    if (data) {
      console.log("LauncherProvider: Initializing launcher client with model data", data)
      client.username = data.username
      client.emptyProjectId = data.empty_project_id
    }

    return client
  }, [apiClient, credentials, queryClient])

  // Update the launcher client with the model data as it is available
  useEffect(() => {
    const queryCache = queryClient.getQueryCache()
    const subscription = queryCache.subscribe((event) => {
      if (
        event.type === "updated" &&
        event.action.type === "success" &&
        matchQuery({ queryKey: ["model"] }, event.query)
      ) {
        const data = event.action.data as ZodModel | undefined
        if (data) {
          console.log("LauncherProvider: Updating launcher client with model data", data)
          launcherClient.emptyProjectId = data.empty_project_id
          launcherClient.username = data.username
        }
      }
    })

    return subscription
  }, [launcherClient, queryClient])

  return <LauncherContext.Provider value={value ?? launcherClient}>{children}</LauncherContext.Provider>
}

export function useLauncherClient() {
  return useContext(LauncherContext)
}
