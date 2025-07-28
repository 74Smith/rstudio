import { createFileRoute } from "@tanstack/react-router"
import { JobDetailsPage } from "@/components/jobs/job_details_page"

export const Route = createFileRoute("/projects/jobs/$jobId")({
  component: RouteComponent
})

function RouteComponent() {
  const { jobId } = Route.useParams()

  return <JobDetailsPage jobId={jobId} />
}
