import { QueryClient, useQueryClient } from "@tanstack/react-query"
import { produce } from "immer"
import { useEffect } from "react"
import { useModel, useStreamingJobStatus } from "@/lib/api/queries"
import type { ZodJob, ZodJobStatus, ZodModel } from "@/lib/api/schemas"
import { isJobTerminal } from "@/lib/utils/jobs"
import { isSessionTerminal } from "@/lib/utils/sessions"
import { diagnostics } from "@/lib/diagnostics"

const isJobDifferent = (jobs: ZodJob[], jobId: string, status: ZodJobStatus, statusMessage?: string): boolean => {
  const job = jobs.find((j) => j.id === jobId)
  return job ? job.status !== status || job.statusMessage !== statusMessage : false
}

// eslint-disable-next-line @typescript-eslint/no-unnecessary-type-parameters
function updateQueryCaches<T = unknown>(
  client: QueryClient,
  queryKey: readonly unknown[],
  selectJobs: (data: T | undefined) => ZodJob[] | undefined,
  jobId: string,
  status: ZodJobStatus,
  statusMessage?: string
): void {
  client.getQueriesData<T>({ queryKey }).forEach(([key, data]) => {
    // Only update the model cache if the job `status` or `statusMessage` has changed
    if (isJobDifferent(selectJobs(data) ?? [], jobId, status, statusMessage)) {
      // Update the model with the job status updates
      client.setQueryData<T>(key, (old: T | undefined) => {
        if (old) {
          return produce(old, (draft: T) => {
            const jobs = selectJobs(draft) ?? []
            const job = jobs.find((j) => j.id === jobId)
            if (job) {
              // Only update the job if the status has changed
              if (job.status !== status) {
                job.status = status
                job.lastUpdateTime = Date.now()
              }

              if (job.statusMessage !== statusMessage) {
                job.statusMessage = statusMessage
                job.lastUpdateTime = Date.now()
              }
            }
          })
        }
      })
    }
  })
}

/**
 * Monitors the status of streaming jobs and updates the model accordingly.
 *
 * It is only enabled when there are active sessions or jobs.
 */
export function StreamingJobStatusMonitor() {
  // Select whether the monitor should be enabled based on the current model state.
  const { data: enabled } = useModel({
    select: (data: ZodModel) => {
      return (
        // Active sessions
        data.sessions.some((session) => session.activity_state && !isSessionTerminal(session.activity_state)) ||
        // Active jobs
        data.jobs.some((job) => !isJobTerminal(job.status)) ||
        // Fallback
        false
      )
    }
  })

  const client = useQueryClient()
  const { data } = useStreamingJobStatus({ enabled: Boolean(enabled) })

  useEffect(() => {
    if (!data || data.length === 0) {
      return
    }

    // Grab last frame of data
    const { jobId, status, statusMessage } = data[data.length - 1]
    const model = client.getQueryData<ZodModel>(["model"])

    // Update the query caches
    updateQueryCaches<ZodModel>(client, ["model"], (data) => data?.jobs, jobId, status, statusMessage)
    updateQueryCaches<ZodJob[]>(client, ["jobInfoList"], (data) => data, jobId, status, statusMessage)
    updateQueryCaches<ZodJob[]>(client, ["jobInfoListIds"], (data) => data, jobId, status, statusMessage)

    // Find the job
    const job = model?.jobs.find((j) => j.id === jobId)

    diagnostics.log("SSE_JOB_UPDATE", `${job?.status ?? "unknown"} -> ${status}`, {
      jobId: jobId.slice(-8),
      found: !!job
    })

    if (
      // If the job status has changed, invalidate the query to refetch the model
      job &&
      job.status !== status
    ) {
      diagnostics.log("MODEL_INVALIDATE", `job=${jobId.slice(-8)} status changed`)
      client.invalidateQueries({ queryKey: ["model"] })
    } else if (
      // If any session is in the `starting` state: Sessions and their underlying jobs are not
      // always in sync, especially this state.
      model?.sessions.some((session) => session.activity_state === "starting") ||
      // There's no way to ensure the current model has any reference to a new job (e.g. it is not found)
      // If the new job is in a running state, we expect it eventually e.g. on next model fetch.
      (!job && status === "Running")
    ) {
      const reason = !job ? "new running job" : "session starting"
      diagnostics.log("MODEL_INVALIDATE", `job=${jobId.slice(-8)} ${reason} (delayed 500ms)`)
      // delay to avoid excessive polling.
      const timeout = setTimeout(() => client.invalidateQueries({ queryKey: ["model"] }), 500)
      return () => clearTimeout(timeout)
    }
  }, [client, data])

  return null // This component does not render anything
}
