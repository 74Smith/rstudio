import { type ZodJob, type ZodModel } from "@/lib/api/schemas"
import {
  queryOptions,
  experimental_streamedQuery as streamedQuery,
  useInfiniteQuery,
  useQuery
} from "@tanstack/react-query"
import { isJobTerminal } from "../utils/jobs"
import type { ApiClient } from "./api_client"
import { useApiClient } from "./api_client_provider"
import { HttpError } from "./errors"
import { usePollingStore, type PollingStore } from "./polling_store"

export const useModel = (options?: { enabled?: boolean }) => {
  const apiClient = useApiClient()
  const pollingStore = usePollingStore()
  return useQuery(getModelOptions(apiClient, pollingStore, options))
}

export const usePollingModel = () => {
  const apiClient = useApiClient()
  const pollingStore = usePollingStore()

  return useQuery<ZodModel, Error, ZodModel, string[]>({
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

export const getModelOptions = (
  apiClient: ApiClient,
  pollingStore?: PollingStore,
  options?: { enabled?: boolean; poll?: boolean }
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
        const response = await apiClient.fetchModel({ timestamp, signal })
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
      const response = await apiClient.getCompletedAuditedJobs(pageParam * limit, limit)
      if (response.result) {
        return response.audited_jobs
      } else {
        throw new HttpError(response.error)
      }
    },
    // If the last page has less than LIMIT items, there are no more pages.
    getNextPageParam: (lastPage, _pages, lastPageParam) => {
      return lastPage.length === limit ? lastPageParam + 1 : undefined
    },
    initialPageParam: 0
  })
}

export const useJobInfo = (id: string) => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["jobInfo", id],
    queryFn: async () => {
      const { job } = await apiClient.getJob(id)
      return job
    }
  })
}

export const useJobInfoList = (tags: string[]) => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["jobInfoList", tags],
    queryFn: async () => {
      const { jobs } = await apiClient.getJobs(tags)
      return jobs
    },
    enabled: false
  })
}

// temporary workaround for the fact that useJobInfoList does not support ids
export const useJobInfoListIds = (ids: string[]) => {
  const apiClient = useApiClient()
  return useQuery({
    queryKey: ["jobInfoListIds", ids],
    queryFn: async () => {
      const results = await Promise.all(ids.map((id) => apiClient.getJob(id)))
      return results.map((result) => result.job)
    },
    enabled: false
  })
}

export const useStreamingJobStatus = () => {
  const apiClient = useApiClient()
  const query = queryOptions({
    queryKey: ["jobs", "status"],
    queryFn: streamedQuery({
      queryFn: () => apiClient.streamJobStatus()
    })
  })

  return useQuery(query)
}

export const useStreamingJobOutput = (jobId: string) => {
  const apiClient = useApiClient()
  const query = queryOptions({
    queryKey: ["jobs", "output", jobId],
    queryFn: streamedQuery({
      queryFn: () => apiClient.streamJobOutput(jobId)
    })
  })

  return useQuery(query)
}

export const useStreamingJobResources = (job?: Pick<ZodJob, "id" | "status">) => {
  const apiClient = useApiClient()
  const query = queryOptions({
    queryKey: ["jobs", "resources", job?.id],
    queryFn: streamedQuery({
      queryFn: () => {
        if (!job?.id) {
          throw new Error("Job is required to stream resources")
        }
        return apiClient.streamJobResources(job.id)
      }
    }),
    enabled: job?.status && !isJobTerminal(job.status)
  })

  return useQuery(query)
}
