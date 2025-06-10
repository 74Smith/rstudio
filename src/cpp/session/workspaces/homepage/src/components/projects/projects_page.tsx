import { LoaderIcon } from "@/components/icons/loader_icon"
import { LauncherDialog } from "@/launcher/launcher_dialog"
import { useLauncherClient } from "@/launcher/launcher_provider"
import { useLauncherStore } from "@/launcher/launcher_store"
import { useQuitSessions, useSuspendSessions } from "@/lib/api/mutations"
import { usePollingModel } from "@/lib/api/queries"
import type { Workbench } from "@/lib/workbenches"
import type { RowSelectionState } from "@tanstack/react-table"
import { Loader2Icon, PauseCircleIcon, PlusCircleIcon, PowerCircleIcon } from "lucide-react"
import { useEffect, useState } from "react"
import { Button } from "../ui/button"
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

  const {
    setLauncherOptions,
    setLauncherOpen,
    open: launcherOpen,
    ...launcherOptions
  } = useLauncherStore((state) => state)

  // Poll the model
  const { data: model, isPending, isError } = usePollingModel()

  // Mutations
  const { mutateAsync: doSuspend, isPending: isSuspendPending } = useSuspendSessions()
  const { mutateAsync: doQuit, isPending: isQuitPending } = useQuitSessions()

  // Projects table state
  const [rowSelection, setRowSelection] = useState<RowSelectionState>({})
  const selectedIds = Object.entries(rowSelection)
    .filter((entry) => entry[1])
    .map((entry) => entry[0])

  // Clear row selection when the launcher is opened
  useEffect(() => {
    if (launcherOpen) {
      setRowSelection({})
    }
  }, [launcherOpen])

  if (isPending) {
    return <ProjectsPageLoading />
  }

  if (isError) {
    return <ProjectsPageError />
  }

  const { rows, projects } = mapModelToSessions(model)

  return (
    <>
      <Button
        variant="outline"
        size="sm"
        className="cursor-pointer"
        disabled={selectedIds.length > 1}
        onClick={() => {
          // If there is a single row selected, set the launcher options to that project.
          if (selectedIds.length === 1) {
            const row = rows.find((p) => p.id === selectedIds[0])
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
      <Button
        disabled={isQuitPending || selectedIds.length === 0}
        variant={"outline"}
        size={"sm"}
        className="cursor-pointer"
        onClick={async () => {
          try {
            const sessions = model.sessions.filter((s) => selectedIds.includes(s.id))
            await doQuit(sessions)
            setRowSelection({})
          } catch (error) {
            console.error("Failed to suspend sessions:", error)
            // TODO: Show error notification to the user
          }
        }}
      >
        {isQuitPending ? <Loader2Icon className="animate-spin" /> : <PowerCircleIcon />}
        Quit
      </Button>
      <Button
        disabled={isSuspendPending || selectedIds.length === 0}
        variant={"outline"}
        size={"sm"}
        className="cursor-pointer"
        onClick={async () => {
          try {
            const sessions = model.sessions.filter((s) => selectedIds.includes(s.id))
            await doSuspend(sessions)
            setRowSelection({})
          } catch (error) {
            console.error("Failed to suspend sessions:", error)
            // TODO: Show error notification to the user
          }
        }}
      >
        {isSuspendPending ? <Loader2Icon className="animate-spin" /> : <PauseCircleIcon />}
        Suspend
      </Button>

      {rows.length === 0 ? (
        <ProjectsPageEmpty />
      ) : (
        <ProjectsTable
          data={rows}
          onRowSelectionChange={setRowSelection}
          rowSelection={rowSelection}
          enableRowSelection={!isSuspendPending}
        />
      )}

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
