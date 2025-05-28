import { ProjectsPage } from "@/components/projects/projects_page"
import { createFileRoute } from "@tanstack/react-router"

export const Route = createFileRoute("/")({
  component: Index
})

function Index() {
  return <ProjectsPage />
}
