import { useClient } from "@/client_provider"
import { useQuery } from "@tanstack/react-query"

/**
 * Hook to fetch Config schemas. Will only execute once.
 */
export const useSchemaQuery = () => {
  const client = useClient()

  return useQuery({
    queryKey: ["schema"],
    queryFn: () => {
      return client.configClient.fetchSchema()
    },
    staleTime: Infinity,
    gcTime: Infinity
  })
}

/**
 * Hook to fetch Config values. Will only execute once.
 */
export const useConfigQuery = () => {
  const client = useClient()

  return useQuery({
    queryKey: ["config"],
    queryFn: () => {
      return client.configClient.fecthValues()
    },
    staleTime: Infinity,
    gcTime: Infinity
  })
}
