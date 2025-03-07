import { useClient } from "@/client_provider"
import { Button } from "@/components/ui/button"
import { ProcessStatus } from "@/lib/api"
import { useStatusQuery } from "@/lib/queries"
import { useDataStore } from "@/lib/store"
import { cn } from "@/lib/utils"

const statusColors: Record<ProcessStatus, string> = {
  active: "bg-green-500 border-green-700 border-1",
  inactive: "bg-yellow-500 border-yellow-600 border-1",
  error: "bg-red-500 border-red-700 border-1"
} as const

const statusText: Record<ProcessStatus, string> = {
  active: "Server active",
  inactive: "Server inactive",
  error: "Server error"
} as const

export interface MainToolbarProps {
  pending?: boolean
}

export function MainToolbar({ pending }: MainToolbarProps) {
  const client = useClient().configClient

  const { dirtyKeys, serverStatus } = useDataStore()
  const anyChanges = dirtyKeys.length > 0
  const { launcher: launcherStatus } = serverStatus

  const handleOnPreview = () => {
    client.previewChanges()
  }

  const handleOnReload = () => {
    client.reloadServer()
  }

  return (
    <div className="bg-input flex items-center gap-1 rounded rounded-md p-1" data-launcher-status={launcherStatus}>
      <Button variant="default" onClick={handleOnPreview} disabled={!anyChanges} aria-label="preview changes">
        Preview Changes
      </Button>
      <Button variant="secondary" onClick={handleOnReload} disabled={!anyChanges} aria-label="reload server">
        Reload
      </Button>
      <div
        className={cn(
          "transition-duration-250 ml-3 size-[0.8rem] rounded-full transition",
          statusColors[launcherStatus]
        )}
      />
      {!pending && (
        <div id="launcher-status" className="p-1">
          {statusText[launcherStatus]}
        </div>
      )}
      <div className="flex-1" />
    </div>
  )
}
