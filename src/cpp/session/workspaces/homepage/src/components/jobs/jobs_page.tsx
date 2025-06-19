import { useJobs } from "@/lib/api/use_jobs"
import { JobsTable } from "./jobs_table"
import {} from "@/lib/api/queries"
import { useStreamAndUpdateJobStatus } from "@/lib/api/mutations"

export const JobsPage = () => {
  const { data, isPending, isError } = useJobs()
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

  return <JobsTable data={data} />
}
