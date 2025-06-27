import { useStreamAndUpdateJobStatus } from "@/lib/api/mutations"
import type { ZodJob } from "@/lib/api/schemas"
import { useJobs } from "@/lib/api/use_jobs"
import { cn } from "@/lib/utils"
import { Loader2Icon } from "lucide-react"
import { Button } from "../ui/button"
import { JobsTable } from "./jobs_table"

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

export const JobsPage = () => {
  const { data, isPending, isError, fetchNextPage, isFetchingNextPage, hasNextPage } = useJobs()
  useStreamAndUpdateJobStatus()

  if (isPending) {
    return <div>Loading jobs...</div>
  }

  if (isError) {
    return <div>Error loading jobs!</div>
  }

  if (data.length === 0) {
    return <div>No jobs found!</div>
  }

  return (
    <>
      <JobsTable data={filterJobs(data)} />
      <div className="flex justify-center">
        <Button
          onClick={() => fetchNextPage()}
          disabled={isFetchingNextPage || !hasNextPage}
          size={"lg"}
          className={cn("cursor-pointer", !hasNextPage && "hidden")}
        >
          {isFetchingNextPage && <Loader2Icon className="animate-spin" />}
          Load More
        </Button>
      </div>
    </>
  )
}
