import { PauseCircleIcon, PlusCircleIcon, PowerCircleIcon } from "lucide-react"
import { useEffect } from "react"
import { useShallow } from "zustand/shallow"
import { LoadingSpinner } from "../icons/loading_spinner"
import { toast } from "../toasts/toast"
import { Button } from "../ui/button"
import { type ProjectRow, type ProjectTableRow } from "./projects_table"
import { useProjectsTableStore } from "./projects_table_store"
import { pluralize } from "@/lib/utils/pluralize"
import { cn } from "@/lib/utils"
import { usePollingModel } from "@/lib/api/queries"
import { canSuspendSession } from "@/lib/api/permissions"
import { useQuitSessions, useSuspendSessions } from "@/lib/api/mutations"
import { useLauncherStore } from "@/launcher/launcher_store"
import { log } from "@/lib/logging"

const LauncherButton = ({
  data,
  projects,
  enabled = true,
  pending = false
}: {
  data: ProjectTableRow[]
  projects: ProjectRow[]
  enabled?: boolean
  pending?: boolean
} & React.ComponentProps<"div">) => {
  const {
    setLauncherProject,
    clearLauncherOptions,
    availableWorkbenches,
    setWorkbenches,
    setLauncherOpen,
    open: launcherOpen,
    ...launcherOptions
  } = useLauncherStore(useShallow((state) => state))

  // Projects table state
  const rowSelection = useProjectsTableStore((state) => state.rowSelection)
  const setRowSelection = useProjectsTableStore((state) => state.setRowSelection)

  // Clear row selection when the launcher is opened
  useEffect(() => {
    if (launcherOpen) {
      setRowSelection({})
    }
  }, [launcherOpen, setRowSelection])

  const selectedIds = Object.entries(rowSelection)
    .filter((entry) => entry[1])
    .map((entry) => entry[0])

  return (
    <Button
      variant="outline"
      size="sm"
      className="cursor-pointer"
      disabled={!enabled || selectedIds.length > 1 || pending}
      onClick={() => {
        // If there is a single row selected, set the launcher options to that project.
        // Prevent launching if the row's project is not found
        if (selectedIds.length === 1) {
          const row = data.find((p) => p.id === selectedIds[0])
          if (row) {
            const projectId = row.type === "project" ? row.id : row.projectId
            const notFound = row.type === "project" ? row.notFound : row.projectNotFound
            const project = projects.find((p) => p.id === projectId)
            if (project && !notFound) {
              setLauncherProject({ ...project, last_editor: project.lastEditor })
              setLauncherOpen(true)
              return
            }
          }
        }

        // If the launcher is configured to resume a session or project, reset the state.
        // Otherwise, leave the options as they are so the dialog state remains the same when
        // closed and reopened.
        if (launcherOptions.session || launcherOptions.project) {
          clearLauncherOptions()
        } else {
          // only set the workbenches otherwise - don't clear other options
          setWorkbenches(Array.from(availableWorkbenches))
        }
        setLauncherOpen(true)
      }}
    >
      {pending ? <LoadingSpinner /> : <PlusCircleIcon />}
      New Session
    </Button>
  )
}

const SuspendButton = () => {
  const { data: model } = usePollingModel()

  // Mutations
  const { mutateAsync, isPending } = useSuspendSessions()

  // Projects table state
  const rowSelection = useProjectsTableStore((state) => state.rowSelection)
  const setRowSelection = useProjectsTableStore((state) => state.setRowSelection)

  const selectedIds = Object.entries(rowSelection)
    .filter((entry) => entry[1]) // Filter for selected rows
    .map((entry) => entry[0]) // RowSelectionState -> id

  const canSuspendAll = selectedIds
    .map((id) => model?.sessions.find((s) => s.id === id)) // id -> session
    .every((s) => s && canSuspendSession(s))

  return (
    <Button
      disabled={isPending || selectedIds.length === 0 || !canSuspendAll}
      variant={"outline"}
      size={"sm"}
      className="cursor-pointer"
      onClick={async () => {
        if (!model) {
          console.warn("Failed to suspend session: missing model data")
          return
        }

        const sessions = model.sessions.filter((s) => selectedIds.includes(s.id))
        try {
          await mutateAsync(sessions)
          setRowSelection({})
        } catch (error) {
          log.error("Failed to suspend sessions: ", error)
          toast({
            title: `Error suspending ${pluralize(sessions.length, "session")}`,
            button: {
              label: "Dismiss"
            }
          })
        }
      }}
    >
      {isPending ? <LoadingSpinner /> : <PauseCircleIcon />}
      Suspend
    </Button>
  )
}

const QuitButton = () => {
  const { data: model } = usePollingModel()

  // Mutations
  const { mutateAsync, isPending } = useQuitSessions()

  // Projects table state
  const rowSelection = useProjectsTableStore((state) => state.rowSelection)
  const setRowSelection = useProjectsTableStore((state) => state.setRowSelection)

  const selectedIds = Object.entries(rowSelection)
    .filter((entry) => entry[1])
    .map((entry) => entry[0])

  return (
    <Button
      disabled={isPending || selectedIds.length === 0}
      variant={"outline"}
      size={"sm"}
      className="cursor-pointer"
      onClick={async () => {
        if (!model) {
          return
        }

        const sessions = model.sessions.filter((s) => selectedIds.includes(s.id))
        try {
          await mutateAsync(sessions)
          setRowSelection({})
        } catch (error) {
          console.error("Failed to quit sessions:", error)
          toast({
            title: `Error quitting ${pluralize(sessions.length, "session")}`,
            button: {
              label: "Dismiss"
            }
          })
        }
      }}
    >
      {isPending ? <LoadingSpinner /> : <PowerCircleIcon />}
      Quit
    </Button>
  )
}

export function ProjectsActions({
  data,
  projects,
  className,
  enabled = true,
  pending = false
}: {
  data: ProjectTableRow[]
  projects: ProjectRow[]
  enabled?: boolean
  pending?: boolean
} & React.ComponentProps<"div">) {
  return (
    <div className={cn("flex flex-row gap-2", className)}>
      <LauncherButton data={data} projects={projects} enabled={enabled} pending={pending} />
      <QuitButton />
      <SuspendButton />
    </div>
  )
}
