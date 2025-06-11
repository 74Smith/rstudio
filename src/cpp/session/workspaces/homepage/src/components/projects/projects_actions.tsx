import { useLauncherClient } from "@/launcher/launcher_provider"
import { useLauncherStore } from "@/launcher/launcher_store"
import { useQuitSessions, useSuspendSessions } from "@/lib/api/mutations"
import { usePollingModel } from "@/lib/api/queries"
import { cn } from "@/lib/utils"
import { pluralize } from "@/lib/utils/pluralize"
import type { Workbench } from "@/lib/workbenches"
import { Loader2Icon, PauseCircleIcon, PlusCircleIcon, PowerCircleIcon } from "lucide-react"
import { useEffect } from "react"
import { useShallow } from "zustand/shallow"
import { toast } from "../toasts/toast"
import { Button } from "../ui/button"
import { type ProjectRow, type ProjectTableRow } from "./projects_table"
import { useProjectsTableStore } from "./projects_table_store"

const LauncherButton = ({
  data,
  projects
}: { data: ProjectTableRow[]; projects: ProjectRow[] } & React.ComponentProps<"div">) => {
  const launcherClient = useLauncherClient()
  const {
    setLauncherOptions,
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
  }, [launcherOpen])

  const selectedIds = Object.entries(rowSelection)
    .filter((entry) => entry[1])
    .map((entry) => entry[0])

  return (
    <Button
      variant="outline"
      size="sm"
      className="cursor-pointer"
      disabled={selectedIds.length > 1}
      onClick={() => {
        // If there is a single row selected, set the launcher options to that project.
        if (selectedIds.length === 1) {
          const row = data.find((p) => p.id === selectedIds[0])
          if (row) {
            const projectId = row.type === "project" ? row.id : row.projectId
            const project = projects.find((p) => p.id === projectId)
            if (project) {
              setLauncherOptions({
                project: {
                  id: project.id,
                  name: project.name,
                  path: project.path
                },
                session: undefined,
                workbenches: project.workbenches,
                workbench: undefined
              })
              setLauncherOpen(true)
              return
            }
          }
        }

        // If the launcher is configured to resume a session or project, reset the state.
        // Otherwise, leave the options as they are so the dialog state remains the same when
        // closed and reopened.
        if (launcherOptions.session || launcherOptions.project) {
          setLauncherOptions({
            project: undefined,
            session: undefined,
            workbenches: launcherClient.info?.workbenches
              ? (Object.keys(launcherClient.info.workbenches) as Workbench[])
              : undefined,
            workbench: undefined
          })
        }
        setLauncherOpen(true)
      }}
    >
      <PlusCircleIcon />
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
          console.warn("Failed to suspend session: missing model data")
          return
        }

        const sessions = model.sessions.filter((s) => selectedIds.includes(s.id))
        try {
          await mutateAsync(sessions)
          setRowSelection({})
        } catch (error) {
          console.error("Failed to suspend sessions: ", error)
          toast({
            title: `Error suspending ${pluralize(sessions.length, "session")}`,
            button: {
              label: "Dismiss"
            }
          })
        }
      }}
    >
      {isPending ? <Loader2Icon className="animate-spin" /> : <PauseCircleIcon />}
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
      {isPending ? <Loader2Icon className="animate-spin" /> : <PowerCircleIcon />}
      Quit
    </Button>
  )
}

export function ProjectsActions({
  data,
  projects,
  className
}: { data: ProjectTableRow[]; projects: ProjectRow[] } & React.ComponentProps<"div">) {
  return (
    <div className={cn("flex flex-row gap-2", className)}>
      <LauncherButton data={data} projects={projects} />
      <QuitButton />
      <SuspendButton />
    </div>
  )
}
