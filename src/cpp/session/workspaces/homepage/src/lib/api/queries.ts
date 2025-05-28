import { queryOptions, useQuery } from "@tanstack/react-query"
import type { ApiClient } from "./api_client"
import { useApiClient } from "./api_client_provider"
import type { ZodModel } from "@/components/projects/utils"

export const useModel = () => {
  const apiClient = useApiClient()
  return useQuery(getModelOptions(apiClient))
}

export const usePollingModel = () => {
  const apiClient = useApiClient()

  return useQuery<ZodModel, Error, ZodModel, string[]>({
    ...getModelOptions(apiClient, { poll: true }),
    refetchInterval: (query) => {
      // If the last query was an error, don't refetch. The query will fallback to using the built-in retry handling.
      if (query.state.status === "error") {
        return false
      }

      // Refetch "slowly" if the last query was less than 1 second ago.
      const dataFetchedAt = Math.max(query.state.dataUpdatedAt, query.state.errorUpdatedAt)
      const now = Date.now()
      if (Math.abs(now - dataFetchedAt) < 1_000) {
        return 1_000 // 1 second
      }

      // Refetch immediately by default
      return 1 // 1 millisecond
    },
    // Retry indefinitely
    retry: true
  })
}

export const getModelOptions = (apiClient: ApiClient, options?: { poll?: boolean }) => {
  return queryOptions({
    queryKey: ["model"],
    queryFn: async ({ client, queryKey }) => {
      // If we are polling and on the happy path, we should include the timestamp of the last successful fetch.
      const state = client.getQueryState(queryKey)
      const data = client.getQueryData<ZodModel>(queryKey)
      let timestamp = 0
      if (options?.poll && state?.status !== "error" && data) {
        timestamp = data.timestamp
      }
      return apiClient.fetchModel({ timestamp })
    },
    staleTime: 30_000, // 30 seconds
    ...options
  })
}
