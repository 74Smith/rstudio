import { useClient } from "@/client_provider"
import { useMutation, useQuery } from "@tanstack/react-query"
import { Config, HttpError } from "./api"
import { useDataStore } from "./store"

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
  const { schema } = useDataStore()

  return useQuery({
    queryKey: ["config"],
    queryFn: () => {
      return client.configClient.fetchValues()
    },
    enabled: schema.key !== "initial",
    staleTime: Infinity,
    gcTime: Infinity
  })
}

/**
 * Hook to save the current draft Config values.
 */
export const useSaveConfig = () => {
  const client = useClient()

  return useMutation<Config, HttpError>({
    mutationFn: () => {
      return client.configClient.saveValues()
    }
  })
}

/**
 * Hook to validate the current draft Config values.
 */
export const useValidateConfig = () => {
  const client = useClient()

  return useMutation<unknown, HttpError>({
    mutationFn: async () => {
      await client.configClient.validateValues()
    }
  })
}

export const useStatusQuery = () => {
  const client = useClient()

  return useQuery({
    queryKey: ["status"],
    queryFn: () => {
      return client.configClient.fetchStatus()
    }
  })
}

/**
 * Hook to validate the current draft Config values.
 */
export const useValidateChanges = () => {
  const client = useClient().configClient
  const { lastFetchedConfig, config } = useDataStore()

  return useQuery({
    queryKey: ["changes", lastFetchedConfig, config],
    queryFn: () => {
      return client.validateChanges()
    }
  })
}
