import { createFileRoute } from "@tanstack/react-router"
import { ProjectsPage } from "@/components/projects/projects_page"

export const Route = createFileRoute("/projects/")({
  component: Index
})

function Index() {
  return <ProjectsPage />
}
