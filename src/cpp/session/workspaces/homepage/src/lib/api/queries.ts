import { useQuery } from "@tanstack/react-query"
import { useApiClient } from "./api_client_provider"
import type { ApiClient } from "./api_client"

export const useModel = () => {
  const apiClient = useApiClient()
  return useQuery(getModelOptions(apiClient))
}

export const getModelOptions = (apiClient: ApiClient) => {
  return {
    queryKey: ["model"],
    queryFn: async () => {
      return apiClient.fetchModel()
    },
    staleTime: 1000 * 30 // 30 seconds
  }
}
