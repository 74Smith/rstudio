import { useAuditedJobs, usePollingModel } from "./queries"
import type { ZodJob } from "./schemas"

/**
 * Combines jobs from the model and audited jobs into a single array
 *
 * The audited jobs have ids that are distinct from the model jobs. However, the model jobs have a
 * tag `pwb-audited-job-id:<audited-job-id>` that can be used to reconcile the two.
 *
 * The audited job schema is a superset of the model jobs, so we will prefer them and filter out the model jobs.
 */
function combineJobs(modelJobs: ZodJob[], auditedJobs: ZodJob[]): ZodJob[] {
  // Map the audited jobs to their IDs with a prefix for easier filtering later
  const auditedJobIds = auditedJobs.map((job) => `pwb-audited-job-id:${job.id}`)
  const filteredJobs = modelJobs.filter((job) => !job.tags.some((tag) => auditedJobIds.includes(tag)))
  return filteredJobs.concat(auditedJobs)
}

/**
 * Filter the jobs for the Jobs page.
 */
function filterJobs(jobs: ZodJob[]): ZodJob[] {
  return jobs.filter(
    (job) =>
      // ALL Workbench sessions are identified by the tag `rstudio-r-session` but we include the others for completeness
      !job.tags.includes("rstudio-r-session") &&
      !job.tags.includes("rstudio-positron-session") &&
      !job.tags.includes("rstudio-vscode-session") &&
      !job.tags.includes("rstudio-jupyter-session") &&
      // A genuine Workbench-managed job will always have at least one tag, so
      // skip those that don't.
      //
      // Note: the Slurm Launcher plugin is known to return duplicate and/or
      // incomplete job entries with no tags under some conditions; skipping
      // those entries here avoids erroneously showing active jobs for pending
      // sessions or completed ones for failed sessions.
      job.tags.length > 0
  )
}

/**
 * Sort the jobs for the Jobs page.
 *
 * The most natural sort order will be by submission time, with most recent first.
 */
function sortJobs(jobs: ZodJob[]): ZodJob[] {
  return jobs.sort((a, b) => b.submissionTime - a.submissionTime)
}

interface Result<T> {
  isPending: boolean
  isError: boolean
  data: T | undefined
}
interface PendingResult<T> extends Result<T> {
  isPending: true
  isError: false
  data: undefined
}
interface ErrorResult<T> extends Result<T> {
  isPending: false
  isError: true
  data: undefined
}
interface SuccessResult<T> extends Result<T> {
  isPending: false
  isError: false
  data: T
}

// We use a discriminated union type to represent the different states of the query result.
type QueryResult<T> = PendingResult<T> | ErrorResult<T> | SuccessResult<T>

/**
 * Hook to return the combined jobs from the model and audited jobs.
 */
export const useJobs = (): QueryResult<ZodJob[]> & {
  fetchNextPage: () => void
  isFetchingNextPage: boolean
  hasNextPage: boolean
} => {
  const { data: model, isPending: isModelPending, isError: isModelError } = usePollingModel()
  const {
    data: auditedJobs,
    isPending: isAuditedJobsPending,
    isError: isAuditedJobError,
    fetchNextPage,
    isFetchingNextPage,
    hasNextPage
  } = useAuditedJobs()

  // Intentionally prefer error state over pending state
  if (isModelError || isAuditedJobError) {
    return {
      data: undefined,
      isPending: false,
      isError: true,
      fetchNextPage,
      isFetchingNextPage,
      hasNextPage
    }
  }

  if (isModelPending || isAuditedJobsPending) {
    return {
      data: undefined,
      isPending: true,
      isError: false,
      fetchNextPage,
      isFetchingNextPage,
      hasNextPage
    }
  }

  return {
    data: sortJobs(filterJobs(combineJobs(model.jobs, auditedJobs.pages.flat()))),
    isPending: false,
    isError: false,
    fetchNextPage,
    isFetchingNextPage,
    hasNextPage
  }
}
