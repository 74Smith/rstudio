import { useClient } from "@/client_provider"
import { useIsMutating, useMutation, useQuery } from "@tanstack/react-query"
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

  return useMutation({
    mutationKey: ["save"],
    mutationFn: () => {
      return client.configClient.saveValues()
    }
  })
}

/**
 * Hook to determine if the useSaveConfig hook is mutating.
 */
export const useIsSaveConfigMutating = () => {
  return useIsMutating({ mutationKey: ["save"] }) > 0
}

/**
 * Hook to validate the current draft values.
 *
 * `ConfigClient.validateValues()` will mutate the draft values to include any
 * errors. The return value from this query should generally not be used.
 * Instead, observe errors from the store itself.
 */
export const useValidateConfig = () => {
  const client = useClient()
  return useMutation({
    mutationKey: ["validate"],
    mutationFn: () => {
      return client.configClient.validateValues()
    }
  })
}

/**
 * Hook to determine if the useValidateConfig hook is mutating.
 */
export const useIsValidateConfigFetching = () => {
  return (
    useIsMutating({
      mutationKey: ["validate"]
    }) > 0
  )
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
 * Hook to redeploy.
 */
export const useDeployConfig = () => {
  const client = useClient()

  return useMutation({
    mutationKey: ["deploy"],
    mutationFn: () => {
      return client.configClient.deployValues()
    }
  })
}
