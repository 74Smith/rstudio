import { useQueryClient } from "@tanstack/react-query"
import { useEffect } from "react"
import { useModel, useStreamingJobStatus } from "@/lib/api/queries"
import { isSessionTerminal } from "@/lib/utils/sessions"
import { isJobTerminal } from "@/lib/utils/jobs"

export function StreamingJobStatusMonitor() {
  const { data: model } = useModel()
  const client = useQueryClient()

  // Only enable the streaming job status monitor if:
  const enabled =
    // Active sessions
    model?.sessions.some((session) => session.activity_state && !isSessionTerminal(session.activity_state)) ??
    // Active jobs
    model?.jobs.some((job) => !isJobTerminal(job.status)) ??
    // Fallback
    false

  const { data } = useStreamingJobStatus({ enabled })

  useEffect(() => {
    if (!data) {
      return
    }

    // Grab last frame of data
    const { jobId, status } = data[data.length - 1]

    // Find the job
    const job = model?.jobs.find((j) => j.id === jobId)

    if (
      // If the job status has changed, invalidate the query to refetch the model
      job &&
      job.status !== status
    ) {
      client.invalidateQueries({ queryKey: ["model"] })
    } else if (
      // If any session is in the `starting` state: Sessions and their underlying jobs are not
      // always in sync, especially this state.
      model?.sessions.some((session) => session.activity_state === "starting") ||
      // There's no way to ensure the current model has any reference to a new job (e.g. it is not found)
      // If the new job is in a running state, we expect it eventually e.g. on next model fetch.
      (!job && status === "Running")
    ) {
      // delay to avoid excessive polling.
      const timeout = setTimeout(() => client.invalidateQueries({ queryKey: ["model"] }), 500)
      return () => clearTimeout(timeout)
    }
  }, [client, data, model])

  return null // This component does not render anything
}
