import { LoadingSpinner } from "../icons/loading_spinner"
import { StateError } from "../state_error"
import { StateLoading } from "../state_loading"
import { Button } from "../ui/button"
import { JobsTable } from "./jobs_table"
import { cn } from "@/lib/utils"
import { useJobs } from "@/lib/api/use_jobs"
import type { ZodJob } from "@/lib/api/schemas"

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
  const { data, isPending, isError, fetchNextPage, isFetchingNextPage, hasNextPage, refetch } = useJobs()

  return (
    <div className="flex flex-col">
      <JobsTable data={filterJobs(data ?? [])} />
      {isPending && <StateLoading />}
      {data?.length === 0 && <StateError title={false} description="No jobs found." />}
      {isError && <StateError description="There was an error loading the jobs." refetch={refetch} />}
      {data && (
        <div className="flex justify-center">
          <Button
            onClick={() => fetchNextPage()}
            disabled={isFetchingNextPage || !hasNextPage}
            size={"lg"}
            className={cn("cursor-pointer", !hasNextPage && "hidden")}
          >
            {isFetchingNextPage && <LoadingSpinner />}
            Load More
          </Button>
        </div>
      )}
    </div>
  )
}
