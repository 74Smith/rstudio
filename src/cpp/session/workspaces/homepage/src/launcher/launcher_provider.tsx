import { matchQuery, useQueryClient } from "@tanstack/react-query"
import { useEffect, useMemo, type JSX, type PropsWithChildren } from "react"
import LauncherClient from "./launcher_client"
import { LauncherContext } from "./launcher_context"
import { useCredentials } from "@/credentials/use_credentials"
import { useApiClient } from "@/lib/api/api_client"
import type { ZodModel } from "@/lib/api/schemas"
import { log } from "@/lib/logging"

export const LauncherProvider = ({ value, children }: PropsWithChildren<{ value?: LauncherClient }>): JSX.Element => {
  const queryClient = useQueryClient()
  const apiClient = useApiClient()
  const credentials = useCredentials()

  const launcherClient = useMemo(() => {
    const client = new LauncherClient(apiClient, credentials)

    // Initialize the launcher client with the model data if available
    const data = queryClient.getQueryData<ZodModel>(["model"])
    if (data) {
      log.debug("LauncherProvider: Initializing launcher client with model data", data)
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
          // console.log("LauncherProvider: Updating launcher client with model data", data)
          launcherClient.emptyProjectId = data.empty_project_id
          launcherClient.username = data.username
        }
      }
    })

    return subscription
  }, [launcherClient, queryClient])

  return <LauncherContext.Provider value={value ?? launcherClient}>{children}</LauncherContext.Provider>
}
