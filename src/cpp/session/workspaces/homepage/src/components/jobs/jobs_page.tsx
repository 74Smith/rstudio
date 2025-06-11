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

  const sortedData = [...data.jobs].sort((a, b) => {
    return b.submissionTime - a.submissionTime
  })

  return <JobsTable data={sortedData} />
}
