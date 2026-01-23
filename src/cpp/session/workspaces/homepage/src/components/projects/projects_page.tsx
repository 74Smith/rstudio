import { PlusIcon } from "lucide-react"
import { useRef } from "react"
import { useShallow } from "zustand/shallow"
import { autoJoinToast } from "../toasts/toast"
import { Button } from "../ui/button"
import { ProjectsActions } from "./projects_actions"
import { ProjectsTable, type ProjectRow, type ProjectTableRow } from "./projects_table"
import { mapModelToSessions } from "./utils"
import { useLauncherGetInfo, usePollingModel } from "@/lib/api/queries"
import { useLauncherStore } from "@/launcher/launcher_store"
import { LauncherDialog } from "@/launcher/launcher_dialog"
import { LoaderIcon } from "@/components/icons/loader_icon"
import { mapSessionToStatus } from "@/lib/status"

function ProjectsPageEmpty() {
  const { setLauncherOpen, setWorkbenches, clearLauncherOptions, session, project } = useLauncherStore(
    useShallow((state) => state)
  )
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
        <Button
          onClick={() => {
            // If the launcher is configured to resume a session or project, reset the state.
            // Otherwise, leave the options as they are so the dialog state remains the same when
            // closed and reopened.
            if (session || project) {
              clearLauncherOptions()
            } else {
              // only set the workbenches otherwise - don't clear other options
              setWorkbenches([])
            }
            setLauncherOpen(true)
          }}
        >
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

export function ProjectsPage({
  resumeSession,
  projectId,
  onHandleResume
}: {
  resumeSession?: string
  projectId?: string
  onHandleResume?: () => void
}) {
  // Launcher state
  const setLauncherProject = useLauncherStore((state) => state.setLauncherProject)
  const setLauncherSession = useLauncherStore((state) => state.setLauncherSession)
  const setLauncherOpen = useLauncherStore((state) => state.setLauncherOpen)

  // Poll the model
  const { data: model, isPending, isError } = usePollingModel()

  // Get launcher info
  const { data: launcherInfo, isPending: launcherInfoPending } = useLauncherGetInfo()

  let rows: ProjectTableRow[] = []
  let projects: ProjectRow[] = []
  if (model && !isError) {
    const v = mapModelToSessions(model)
    rows = v.rows
    projects = v.projects
  }

  const handledResume = useRef(false)
  if (!handledResume.current) {
    handledResume.current = true

    const session = model?.sessions.find((s) => s.id === resumeSession)
    if (session) {
      const status = mapSessionToStatus(session, model?.jobs ?? [])
      // If the session can be resumed, open the launcher dialog
      if (status.promptRequired) {
        setLauncherSession(session)
        setLauncherOpen(true)
      }
      // If we have a session and it cannot be resumed, start the auto-join flow.
      else {
        autoJoinToast(session.id)
      }
    }
    // fall back to projectId
    else if (projectId) {
      const project = projects.find((proj) => [...proj.ids.values()].includes(projectId))
      if (project) {
        setLauncherProject({
          id: projectId,
          path: project.path,
          name: project.name,
          last_editor: project.lastEditor,
          workbenches: project.workbenches,
          ids: project.ids
        })
        setLauncherOpen(true)
      }
    }

    onHandleResume?.()
  }

  if (isError) {
    return <ProjectsPageError />
  }

  return (
    <div className="flex w-full flex-col">
      <ProjectsActions
        data={rows}
        projects={projects}
        className="self-center"
        enabled={model !== undefined}
        pending={launcherInfoPending}
      />
      <ProjectsTable data={rows} showRemoveProjects={true} />
      {isPending && <ProjectsPageLoading className="self-center" />}
      {model && rows.length === 0 && <ProjectsPageEmpty />}
      {launcherInfo && <LauncherDialog trigger={null} launcherInfo={launcherInfo} />}
    </div>
  )
}
