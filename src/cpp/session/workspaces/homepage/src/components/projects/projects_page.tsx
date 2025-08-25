import { PlusIcon } from "lucide-react"
import { Button } from "../ui/button"
import { ProjectsActions } from "./projects_actions"
import { ProjectsTable, type ProjectRow, type ProjectTableRow } from "./projects_table"
import { mapModelToSessions } from "./utils"
import { LoaderIcon } from "@/components/icons/loader_icon"
import { LauncherDialog } from "@/launcher/launcher_dialog"
import { useLauncherClient } from "@/launcher/use_launcher_client"
import { useLauncherStore } from "@/launcher/launcher_store"
import { usePollingModel } from "@/lib/api/queries"

function ProjectsPageEmpty() {
  const setLauncherOpen = useLauncherStore((state) => state.setLauncherOpen)
  return (
    <div className="text-center">
      <svg
        fill="none"
        stroke="currentColor"
        viewBox="0 0 24 24"
        aria-hidden="true"
        className="mx-auto size-12 text-gray-400"
      >
        <path
          d="M9 13h6m-3-3v6m-9 1V7a2 2 0 012-2h6l2 2h6a2 2 0 012 2v8a2 2 0 01-2 2H5a2 2 0 01-2-2z"
          strokeWidth={2}
          vectorEffect="non-scaling-stroke"
          strokeLinecap="round"
          strokeLinejoin="round"
        />
      </svg>
      <h3 className="mt-2 text-sm font-semibold text-gray-900">No projects</h3>
      <p className="mt-1 text-sm text-gray-500">Get started by creating a new session.</p>
      <div className="mt-6">
        <Button onClick={() => setLauncherOpen(true)}>
          <PlusIcon aria-hidden="true" className="mr-1.5 -ml-0.5 size-5" />
          New Session
        </Button>
      </div>
    </div>
  )
}

function ProjectsPageError() {
  return <div>Error loading projects!</div>
}

function ProjectsPageLoading({ ...props }: React.ComponentProps<"div">) {
  return (
    <div {...props}>
      <LoaderIcon />
    </div>
  )
}

export function ProjectsPage() {
  const launcherClient = useLauncherClient()

  // Poll the model
  const { data: model, isPending, isError } = usePollingModel()

  if (isError) {
    return <ProjectsPageError />
  }

  let rows: ProjectTableRow[] = []
  let projects: ProjectRow[] = []
  if (model) {
    const v = mapModelToSessions(model)
    rows = v.rows
    projects = v.projects
  }

  return (
    <div className="flex w-full flex-col">
      <ProjectsActions data={rows} projects={projects} className="self-center" enabled={model !== undefined} />
      <ProjectsTable data={rows} />
      {isPending && <ProjectsPageLoading className="self-center" />}
      {model && rows.length === 0 && <ProjectsPageEmpty />}
      <LauncherDialog launcherClient={launcherClient} trigger={null} />
    </div>
  )
}
