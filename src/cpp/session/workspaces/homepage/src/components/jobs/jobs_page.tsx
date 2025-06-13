import { usePollingModel } from "@/lib/api/queries"
import { JobsTable } from "./jobs_table"

export const JobsPage = () => {
  const { data, isPending, isError } = usePollingModel()

  if (isPending) {
    return <div>Loading jobs...</div>
  }

  if (isError) {
    return <div>Error loading jobs!</div>
  }

  if (data.jobs.length === 0) {
    return <div>No jobs found!</div>
  }

  const jobs = data.jobs
    .filter(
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
    // Sort jobs by submission time, most recent first
    .sort((a, b) => b.submissionTime - a.submissionTime)

  return <JobsTable data={jobs} />
}
