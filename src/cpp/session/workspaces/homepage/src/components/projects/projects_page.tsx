import { LoaderIcon } from "@/components/icons/loader_icon"
import { LauncherDialog } from "@/launcher/launcher_dialog"
import { useLauncherClient } from "@/launcher/launcher_provider"
import { useLauncherStore } from "@/launcher/launcher_store"
import { usePollingModel } from "@/lib/api/queries"
import { ProjectsTable } from "./projects_table"
import { mapModelToSessions } from "./utils"
import { ProjectsActions } from "./projects_actions"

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

  const {
    setLauncherOptions,
    setLauncherOpen,
    open: launcherOpen,
    ...launcherOptions
  } = useLauncherStore((state) => state)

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

      <LauncherDialog
        launcherClient={launcherClient}
        trigger={null}
        open={launcherOpen}
        onOpenChange={setLauncherOpen}
        {...launcherOptions}
      />
    </>
  )
}
