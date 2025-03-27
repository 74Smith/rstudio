import { useClient } from "@/client_provider"
import { Button } from "@/components/ui/button"
import {
  Dialog,
  DialogClose,
  DialogContent,
  DialogDescription,
  DialogFooter,
  DialogHeader,
  DialogTitle,
  DialogTrigger
} from "@/components/ui/dialog"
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

  const handleOnDeploy = () => {
    client.deployValues()
  }

  return (
    <div className={cn("bg-input-light z-50 flex h-9 items-center gap-1 rounded-md p-1", className)}>
      {previewingChanges ? (
        <>
          <Button variant="ghost" className="size-7" onClick={onClosePreview} aria-label="back to editor">
            <ChevronLarge className="-rotate-90" />
          </Button>
          <div className="flex items-center gap-[1px]">
            <OnSaveDialog
              onClose={(confirmed) => {
                if (!confirmed) {
                  return
                }
                handleOnSave()
              }}
            >
              <Button
                variant="default"
                className="h-7 rounded-r-none"
                disabled={!enabled}
                aria-label="validate and save changes to server"
              >
                Save Changes
              </Button>
            </OnSaveDialog>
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
          <OnSaveDialog
            title="Deploy changes"
            description="Are you sure you want to deploy changes?"
            confirmText="Deploy"
            onClose={(confirmed) => {
              if (!confirmed) {
                return
              }
              handleOnDeploy()
            }}
          >
            <Button variant="outline" className="h-7" onClick={handleOnDeploy} aria-label="Deploy changes">
              Deploy Changes
            </Button>
          </OnSaveDialog>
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

interface SaveDialogProps {
  title?: React.ReactNode
  description?: React.ReactNode
  children?: React.ReactNode
  onClose: (confirmed: boolean) => void
  confirmText?: string
  cancelText?: string
}

function OnSaveDialog({
  title = "Save changes",
  description = "Are you sure you want to save changes?",
  children,
  onClose,
  confirmText = "Save changes",
  cancelText = "Cancel"
}: SaveDialogProps) {
  return (
    <Dialog>
      <DialogTrigger asChild>{children ?? <Button variant="default">Save Changes</Button>}</DialogTrigger>
      <DialogContent>
        <DialogHeader>
          <DialogTitle>{title}</DialogTitle>
          <DialogDescription>{description}</DialogDescription>
        </DialogHeader>
        <DialogFooter>
          <DialogClose asChild>
            <Button
              onClick={() => {
                onClose(false)
              }}
              type="submit"
              variant="secondary"
            >
              {cancelText}
            </Button>
          </DialogClose>
          <DialogClose asChild>
            <Button
              onClick={() => {
                onClose(false)
              }}
              type="submit"
              variant="default"
            >
              {confirmText}
            </Button>
          </DialogClose>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  )
}
