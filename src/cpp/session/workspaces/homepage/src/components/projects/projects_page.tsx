import { LoaderIcon } from "@/components/icons/loader_icon"
import { LauncherDialog } from "@/launcher/launcher_dialog"
import { useLauncherClient } from "@/launcher/launcher_provider"
import { useQuitSessions, useSuspendSessions } from "@/lib/api/mutations"
import { usePollingModel } from "@/lib/api/queries"
import type { RowSelectionState } from "@tanstack/react-table"
import { Loader2Icon, PauseCircleIcon, PlusCircleIcon, PowerCircleIcon } from "lucide-react"
import { useState } from "react"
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

  if (isPending) {
    return <ProjectsPageLoading />
  }

  if (isError) {
    return <ProjectsPageError />
  }

  const projects = mapModelToSessions(model)

  const launcherDialogTrigger = (
    <Button variant="outline" size="sm" className="cursor-pointer">
      <PlusCircleIcon />
      New Session
    </Button>
  )

  return (
    <>
      <LauncherDialog launcherClient={launcherClient} trigger={launcherDialogTrigger} />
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

      {projects.length === 0 ? (
        <ProjectsPageEmpty />
      ) : (
        <ProjectsTable
          data={projects}
          onRowSelectionChange={setRowSelection}
          rowSelection={rowSelection}
          enableRowSelection={!isSuspendPending}
        />
      )}
    </>
  )
}
