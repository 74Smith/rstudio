import { useClient } from "@/client_provider"
import { Button } from "@/components/ui/button"
import { DropdownMenu, DropdownMenuContent, DropdownMenuItem, DropdownMenuTrigger } from "@/components/ui/dropdown-menu"
import { ChevronLarge } from "@/icons/chev_lg"
import { useAnyDirtyNodes, useHighestErrorLevel } from "@/lib/store"
import { cn } from "@/lib/utils"

export interface MainToolbarProps {
  pending?: boolean
  previewingChanges?: boolean
  onPreview?: () => void
  onClosePreview?: () => void
}

export function MainToolbar({
  previewingChanges = false,
  onPreview,
  onClosePreview,
  className
}: MainToolbarProps & React.ComponentProps<"div">) {
  const client = useClient().configClient

  // Find all the dirty nodes
  const isDirty = useAnyDirtyNodes()
  const highestErrorLevel = useHighestErrorLevel()

  const enabled = isDirty && highestErrorLevel !== "error"

  const handleOnSave = () => {
    client.saveValues()
  }

  const handleOnValidate = () => {
    client.validateValues()
  }

  return (
    <div className={cn("bg-input-light z-50 flex h-9 items-center gap-1 rounded-md p-1", className)}>
      {previewingChanges ? (
        <>
          <Button variant="ghost" className="size-7" onClick={onClosePreview} aria-label="back to editor">
            <ChevronLarge className="-rotate-90" />
          </Button>
          <div className="flex items-center gap-[1px]">
            <Button
              variant="default"
              className="h-7 rounded-r-none"
              onClick={handleOnSave}
              disabled={!enabled}
              aria-label="validate and save changes to server"
            >
              Save Changes
            </Button>
            <DropdownMenu>
              <DropdownMenuTrigger asChild>
                <Button variant="default" className="size-7 rounded-l-none" disabled={!enabled}>
                  <ChevronLarge className="scale-70 rotate-180" />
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
        <Button variant="default" className="h-7" onClick={onPreview} disabled={!enabled} aria-label="preview changes">
          {highestErrorLevel === "error" && <div className="size-2 rounded-full bg-red-500" />}
          Review Changes
        </Button>
      )}
    </div>
  )
}
