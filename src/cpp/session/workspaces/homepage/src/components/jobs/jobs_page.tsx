import { useStreamAndUpdateJobStatus } from "@/lib/api/mutations"
import {} from "@/lib/api/queries"
import { useJobs } from "@/lib/api/use_jobs"
import { cn } from "@/lib/utils"
import { Loader2Icon } from "lucide-react"
import { Button } from "../ui/button"
import { JobsTable } from "./jobs_table"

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
      <JobsTable data={data} />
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
