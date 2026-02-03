import {
  queryOptions,
  experimental_streamedQuery as streamedQuery,
  useInfiniteQuery,
  useQuery
} from "@tanstack/react-query"
import { getAuditedJobId, isJobTerminal } from "../utils/jobs"
import { Positron, VSCode } from "../workbenches"
import { log } from "../logging"
import type { ApiClient } from "./api_client"
import { useApiClient } from "./api_client"
import { HttpError } from "./errors"
import { usePollingStore, type PollingStore } from "./polling_store"
import { populateDatabases } from "./code_oss_db"
import { sessionExpirationsNeedUpdate, useExpirationStore } from "./expiration_store"
import {
  type OAuthIntegrationType,
  type ZodJob,
  type ZodModel,
  type ZodOAuthIntegration,
  type ZodOAuthProvider
} from "@/lib/api/schemas"
import { validateResourceProfile } from "@/launcher/utils"
import { diagnostics } from "@/lib/diagnostics"

export const useModel = <T = ZodModel>(options?: { enabled?: boolean; select?: (data: ZodModel) => T }) => {
  const apiClient = useApiClient()
  const pollingStore = usePollingStore()
  return useQuery(getModelOptions(apiClient, pollingStore, options))
}

export const usePollingModel = () => {
  const apiClient = useApiClient()
  const pollingStore = usePollingStore()

  return useQuery({
    ...getModelOptions(apiClient, pollingStore, { poll: true }),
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
    // The default retryDelay is set to double (starting at 1000ms) with each attempt, but not exceed 30 seconds.
    // We store the retryDelay value because when combined with the time of the last error, you can determine when the
    // next query function will be executed.
    retryDelay: (failureCount) => {
      const retryDelay = Math.min(1000 * 2 ** failureCount, 30000)
      pollingStore.setRetryDelay(retryDelay)
      return retryDelay
    },
    // Retry indefinitely
    retry: true
  })
}

export const getModelOptions = <T = ZodModel>(
  apiClient: ApiClient,
  pollingStore?: PollingStore,
  options?: { enabled?: boolean; poll?: boolean; select?: (data: ZodModel) => T }
) => {
  return queryOptions({
    queryKey: ["model"],
    queryFn: async ({ client, queryKey, signal }) => {
      // Set the model in a `querying` state
      pollingStore?.setIsQuerying(true)

      // If we are polling and on the happy path, include the timestamp of the last successful fetch.
      // If the timestamp is 0, the server will respond immediately.
      // If the timestamp is non-zero, the server will only response if there are new changes since that timestamp.
      // If the query is invalidated, do not use the last timestamp. This results in the query
      // fetching with timetamp=0, receiving an immediate result, and then continuing polling with
      // the last timestamp like so:
      //
      // /api/model?timestamp=1748883846892 (long poll)
      // (invalidated)
      // /api/model?timestamp=0 (immediate response)
      // /api/model?timestamp=1748883877923 (long poll)
      //
      // Only include the timestamp if the query state is not an error.
      const state = client.getQueryState(queryKey)
      const data = client.getQueryData<ZodModel>(queryKey)
      let timestamp = 0
      if (
        options?.poll &&
        !state?.isInvalidated &&
        state?.status === "success" &&
        state.fetchFailureCount === 0 &&
        data
      ) {
        timestamp = data.timestamp
      }

      try {
        diagnostics.log("MODEL_FETCH_START", "Fetching model", { requestTimestamp: timestamp })

        const response = await apiClient.fetchModel({ timestamp, signal })

        const statusCounts: Record<string, number> = {}
        for (const session of response.sessions) {
          const state = session.activity_state?.toLowerCase() ?? "unknown"
          statusCounts[state] = (statusCounts[state] ?? 0) + 1
        }
        diagnostics.log("MODEL_RECEIVED", "Model received", {
          timestamp: response.timestamp,
          sessionCount: response.sessions.length,
          statusDistribution: statusCounts
        })

        pollingStore?.setJobsError(response.jobs_error ?? undefined)
        // On success, reset error counter
        pollingStore?.resetError()
        return response
      } catch (error) {
        // On error, increment error counter
        pollingStore?.incrementError()
        throw error
      } finally {
        // Reset the `querying` state
        pollingStore?.setIsQuerying(false)
      }
    },
    staleTime: 30_000, // 30 seconds
    ...options
  })
}

/**
 * Hook to fetch completed audited jobs.
 */
export const useAuditedJobs = (limit = 100) => {
  const apiClient = useApiClient()
  return useInfiniteQuery({
    queryKey: ["audited-jobs"],
    queryFn: async ({ pageParam = 0 }) => {
      try {
        const response = await apiClient.getCompletedAuditedJobs(pageParam * limit, limit)
        if (response.result) {
          return response.audited_jobs
        } else {
          throw new HttpError(response.error)
        }
      } catch (error) {
        // The audited jobs API returns a 404 when the feature is not enabled.
        // Gracefully return an empty array in this case.
        if (error instanceof HttpError && error.status === 404) {
          return []
        }

        // Rethrow any other error to be handled by the query
        throw error
      }
    },
    // If the last page has less than LIMIT items, there are no more pages.
    getNextPageParam: (lastPage, _pages, lastPageParam) => {
      return lastPage.length >= limit ? lastPageParam + 1 : undefined
    },
    initialPageParam: 0
  })
}

export const useJobInfo = (job?: Pick<ZodJob, "id" | "tags">) => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["jobInfo", job?.id, job?.tags],
    queryFn: async () => {
      if (!job) {
        throw new Error("Job is required to fetch job info")
      }
      const auditedId = getAuditedJobId(job)
      if (auditedId) {
        const { audited_job } = await apiClient.getAuditedJob(auditedId)
        return audited_job
      }
      const result = await apiClient.getJob(job.id)
      return result.job
    }
  })
}

export const useJobInfoList = (tags: string[], options = { enabled: false }) => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["jobInfoList", tags],
    queryFn: async () => {
      const { jobs } = await apiClient.getJobs(tags)
      return jobs
    },
    ...options
  })
}

// temporary workaround for the fact that useJobInfoList does not support ids
export const useJobInfoListIds = (ids: string[], options = { enabled: false }) => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["jobInfoListIds", ids],
    queryFn: async () => {
      const results = await Promise.all(ids.map((id) => apiClient.getJob(id)))
      return results.map((result) => result.job)
    },
    ...options
  })
}

export const useStreamingJobStatus = (options?: { enabled: boolean }) => {
  const apiClient = useApiClient()
  const query = queryOptions({
    queryKey: ["jobs", "status"],
    queryFn: streamedQuery({
      queryFn: ({ signal }) => {
        return apiClient.streamJobStatus(signal)
      }
    }),
    ...options
  })

  return useQuery(query)
}

export const useStreamingJobOutput = (job?: Pick<ZodJob, "id" | "status" | "tags">) => {
  const apiClient = useApiClient()
  const query = queryOptions({
    queryKey: ["jobs", "output", job?.id, job?.tags],
    queryFn: streamedQuery({
      queryFn: ({ signal }) => {
        if (!job) {
          throw new Error("Job is required to stream output")
        }
        const auditedId = getAuditedJobId(job)
        if (auditedId) {
          return apiClient.streamAuditedJobOutput(auditedId, signal)
        }
        return apiClient.streamJobOutput(job.id, signal)
      }
    }),
    enabled: !!job
  })

  return useQuery(query)
}

export const useStreamingJobResources = (job?: Pick<ZodJob, "id" | "status" | "tags">) => {
  const apiClient = useApiClient()
  const query = queryOptions({
    queryKey: ["jobs", "resources", job?.id, job?.tags],
    queryFn: streamedQuery({
      queryFn: ({ signal }) => {
        if (!job?.id) {
          throw new Error("Job is required to stream resources")
        }
        return apiClient.streamJobResources(job.id, signal)
      }
    }),
    enabled: job?.status && !isJobTerminal(job.status)
  })

  return useQuery(query)
}

export const useAuditedJobDetails = (id: string) => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["auditedJobDetails", id],
    queryFn: async () => {
      const { audit_details } = await apiClient.getAuditedJobDetails(id)
      return audit_details
    }
  })
}

// -------- Code OSS Database Management --------
export const useLoadCodeOssDb = (type: typeof VSCode | typeof Positron) => {
  const apiClient = useApiClient()
  const { data: model } = useModel()

  // only want to enable the query if the setting is true or undefined
  // false means don't bother with database management for this editor
  let enabled = false
  if (model) {
    switch (type) {
      case VSCode:
        enabled = model.clear_vscode_db_on_logout ?? true
        break
      case Positron:
        enabled = model.clear_positron_db_on_logout ?? true
        break
    }
  }
  return useQuery({
    queryKey: ["loadCodeOssDb", type],
    queryFn: async () => {
      const { result } = await apiClient.loadCodeOssDb(type)
      log.debug(`Loaded ${type} database`, result)
      await populateDatabases(result)
      return result
    },
    retry: 2,
    enabled
  })
}

export const useSessionLastSeen = () => {
  const apiClient = useApiClient()
  const { data: model } = usePollingModel()
  const expirationData = useExpirationStore((state) => state.expirations)
  const updateExpirations = useExpirationStore((state) => state.updateExpirations)
  return useQuery({
    queryKey: ["sessionLastSeen"],
    queryFn: async () => {
      if (!model?.username) {
        throw new Error("Model username is required to fetch session expirations")
      }
      const needsUpdate = sessionExpirationsNeedUpdate(expirationData, model)
      const { timeouts } = needsUpdate.length
        ? await apiClient.getLastSeen(model.username, needsUpdate)
        : { timeouts: [] }
      timeouts.map((timeout) => ({
        ...timeout,
        sessionId: timeout.sessionId.slice(-8) // Shorten to last 8 characters
      }))
      updateExpirations(timeouts, model)
      return timeouts
    },
    refetchInterval: 60_000,
    enabled: !!model
  })
}

export const useOAuthProviders = () => {
  const apiClient = useApiClient()
  return useQuery({
    staleTime: "static",
    queryKey: ["oAuthIntegrations"],
    queryFn: async () => {
      const providersMap = new Map<
        OAuthIntegrationType,
        Omit<ZodOAuthProvider, "integrations"> & { integrations: Map<string, ZodOAuthIntegration> }
      >()

      // TODO: remove try-catch here
      try {
        const { error, providers } = await apiClient.getOAuthIntegrations()
        if (error) {
          // TODO: throw the error
          // throw new HttpError(error)
          // ignore for now because endpoint doesn't exist in prod
        }
        for (const provider of providers) {
          const integrationMap = new Map(provider.integrations.map((int) => [int.client_id, int]))
          providersMap.set(provider.type, { ...provider, integrations: integrationMap })
        }
      } catch (_err) {
        // bury error - expecting a 404 in non-dev envs
      }

      const databricksResult = await apiClient.getDatabricksInstances()
      let provider = providersMap.get("databricks") ?? { type: "databricks", integrations: new Map(), error: undefined }
      if (databricksResult.error) {
        provider.error = databricksResult.error
      }

      for (const databricksInstance of databricksResult.instances ?? []) {
        if (!databricksInstance.client_id) {
          continue
        }
        provider.integrations.set(databricksInstance.client_id, {
          type: "databricks",
          client_id: databricksInstance.client_id,
          ...databricksInstance
        })
      }
      providersMap.set("databricks", provider)

      const snowflakeResult = await apiClient.getSnowflakeAccounts()
      provider = providersMap.get("snowflake") ?? { type: "snowflake", integrations: new Map(), error: undefined }
      if (snowflakeResult.error) {
        provider.error = snowflakeResult.error
      }

      for (const snowflakeAccount of snowflakeResult.accounts ?? []) {
        provider.integrations.set(snowflakeAccount.client_id, {
          type: "snowflake",
          ...snowflakeAccount
        })
      }
      providersMap.set("snowflake", provider)

      return new Map(
        Array.from(providersMap.entries()).map(([type, provider]) => [
          type,
          { type, error: provider.error, integrations: Array.from(provider.integrations.values()) }
        ])
      )
    }
  })
}

export const useLauncherGetInfo = () => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["getInfo"],
    queryFn: async () => {
      const result = await apiClient.getLauncherInfo()
      for (const cluster of result.clusters) {
        for (const resourceProfile of cluster.resourceProfiles) {
          resourceProfile.validationErrors = validateResourceProfile(cluster, resourceProfile)
        }
      }
      return result
    }
  })
}
