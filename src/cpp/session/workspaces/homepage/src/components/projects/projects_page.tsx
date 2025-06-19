import { LoaderIcon } from "@/components/icons/loader_icon"
import { LauncherDialog } from "@/launcher/launcher_dialog"
import { useLauncherClient } from "@/launcher/launcher_provider"
import { usePollingModel } from "@/lib/api/queries"
import { ProjectsActions } from "./projects_actions"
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
  const launcherClient = useLauncherClient()

  // Poll the model
  const { data: model, isPending, isError } = usePollingModel()

  if (isPending) {
    return <ProjectsPageLoading />
  }

  if (isError) {
    return <ProjectsPageError />
  }

  const { rows, projects } = mapModelToSessions(model)

  return (
    <>
      <div className="flex flex-col">
        <ProjectsActions data={rows} projects={projects} className="self-center" />
        {rows.length === 0 ? <ProjectsPageEmpty /> : <ProjectsTable data={rows} />}
      </div>

      <LauncherDialog launcherClient={launcherClient} trigger={null} />
    </>
  )
}
