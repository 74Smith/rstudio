import { createFileRoute, useNavigate } from "@tanstack/react-router"
import { useCallback } from "react"
import { ProjectsPage } from "@/components/projects/projects_page"

export const Route = createFileRoute("/projects/")({
  component: Index
})

function Index() {
  const { resumeSession, projectId } = Route.useSearch()
  const nav = useNavigate()
  const onHandleResume = useCallback(() => {
    if (resumeSession || projectId) {
      nav({
        to: "/projects",
        // this clears the search params so that redirect looping cannot occur,
        // and refreshing the page does not re-open the dialog
        search: () => ({})
      })
    }
  }, [nav, resumeSession, projectId])
  return <ProjectsPage resumeSession={resumeSession} projectId={projectId} onHandleResume={onHandleResume} />
}
