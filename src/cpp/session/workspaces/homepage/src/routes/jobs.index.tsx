import { createFileRoute } from "@tanstack/react-router"
import { JobsPage } from "@/components/jobs/jobs_page"

export const Route = createFileRoute("/jobs/")({
  component: RouteComponent
})

function RouteComponent() {
  return <JobsPage />
}
