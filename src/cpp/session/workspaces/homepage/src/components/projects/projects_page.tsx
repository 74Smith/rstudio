import { LoaderIcon } from "@/components/icons/loader_icon"
import { LauncherDialog } from "@/launcher/launcher_dialog"
import { useLauncherClient } from "@/launcher/launcher_provider"
import { usePollingModel } from "@/lib/api/queries"
import { ProjectsTable } from "./projects_table"
import { mapModelToSessions } from "./utils"

function ProjectsPageEmpty() {
  return <div>No projects found!</div>
}

function ProjectsPageError() {
  return <div>Error loading projects!</div>
}

function ProjectsPageLoading() {
  return (
    <div>
      <LoaderIcon />
    </div>
  )
}

export function ProjectsPage() {
  const { data, isPending, isError } = usePollingModel()
  const launcherClient = useLauncherClient()

  if (isPending) {
    return <ProjectsPageLoading />
  }

  if (isError) {
    return <ProjectsPageError />
  }

  const projects = mapModelToSessions(data)
  if (projects.length === 0) {
    return <ProjectsPageEmpty />
  }

  return (
    <>
      <LauncherDialog launcherClient={launcherClient} />
      <ProjectsTable data={projects} />
    </>
  )
}
