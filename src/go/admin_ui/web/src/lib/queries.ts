import { useClient } from "@/client_provider"
import { useQuery } from "@tanstack/react-query"

/**
 * React query to fetch the Configuration Schema.
 */
export const useSchemaQuery = () => {
  const client = useClient()

  return useQuery({
    queryKey: ["schema"],
    queryFn: () => {
      return client.configClient.fetchSchema()
    }
  })
}
