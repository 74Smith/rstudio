import { useClient } from "@/client_provider"
import { Button } from "@/components/ui/button"
import { DropdownMenu, DropdownMenuContent, DropdownMenuItem, DropdownMenuTrigger } from "@/components/ui/dropdown-menu"
import { ChevronLarge } from "@/icons/chev_lg"
import { ProcessStatus } from "@/lib/api"
import { useAnyDirtyNodes, useDataStore, useHighestErrorLevel } from "@/lib/store"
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
  previewingChanges?: boolean
  onPreview?: () => void
  onClosePreview?: () => void
}

export function MainToolbar({
  pending,
  previewingChanges = false,
  onPreview,
  onClosePreview,
  className
}: MainToolbarProps & React.ComponentProps<"div">) {
  const client = useClient().configClient

  const { serverStatus } = useDataStore()

  // Find all the dirty nodes
  const isDirty = useAnyDirtyNodes()
  const highestErrorLevel = useHighestErrorLevel()
  const { launcher: launcherStatus } = serverStatus

  const enabled = isDirty && highestErrorLevel !== "error"

  const handleOnSave = () => {
    client.saveValues()
  }

  const handleOnValidate = () => {
    client.validateValues()
  }

  return (
    <div
      className={cn("bg-input z-50 flex items-center rounded-md p-1", className)}
      data-launcher-status={launcherStatus}
    >
      {previewingChanges ? (
        <>
          <Button variant="ghost" size="icon" onClick={onClosePreview} aria-label="back to editor">
            <ChevronLarge className="-rotate-90" />
          </Button>
          <div className="flex items-center gap-[1px]">
            <Button
              variant="default"
              className="rounded-r-none"
              onClick={handleOnSave}
              disabled={!enabled}
              aria-label="validate and save changes to server"
            >
              Save Changes
            </Button>
            <DropdownMenu>
              <DropdownMenuTrigger asChild>
                <Button variant="default" className="rounded-l-none" size="icon" disabled={!enabled}>
                  <ChevronLarge className="scale-80 rotate-180" />
                </Button>
              </DropdownMenuTrigger>
              <DropdownMenuContent>
                <DropdownMenuItem aria-label="validate changes without saving" onClick={handleOnValidate}>
                  Validate Changes
                </DropdownMenuItem>
              </DropdownMenuContent>
            </DropdownMenu>
          </div>
        </>
      ) : (
        <Button variant="default" onClick={onPreview} disabled={!enabled} aria-label="preview changes">
          {highestErrorLevel === "error" && <div className="size-2 rounded-full bg-red-500" />}
          Preview Changes
        </Button>
      )}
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
    </div>
  )
}
