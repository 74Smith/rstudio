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
import { ChevronLarge } from "@/icons/chev_lg"
import { HttpError, ValidationError } from "@/lib/api"
import { useDeployConfig, useIsSaveConfigMutating, useIsValidateConfigFetching } from "@/lib/queries"
import { useAnyDirtyNodes, useHighestErrorLevel } from "@/lib/store"
import { cn } from "@/lib/utils"
import { Loader2 } from "lucide-react"
import { toast } from "sonner"

export interface MainToolbarProps {
  pending?: boolean
  previewingChanges?: boolean
  onPreview?: () => void
  onClosePreview?: () => void | Promise<void>
  onSave?: () => Promise<void>
}

export function MainToolbar({
  previewingChanges = false,
  onPreview,
  onClosePreview,
  onSave,
  className
}: MainToolbarProps & React.ComponentProps<"div">) {
  const isValidating = useIsValidateConfigFetching()
  const isSaving = useIsSaveConfigMutating()

  // Find all the dirty nodes
  const isDirty = useAnyDirtyNodes()
  const highestErrorLevel = useHighestErrorLevel()

  const { mutateAsync: doDeploy, isPending: isDeploying } = useDeployConfig()

  const enabled = !isSaving && !isValidating && isDirty && highestErrorLevel !== "error"

  const onConfirmDeploy = async (confirmed: boolean) => {
    if (!confirmed) {
      return
    }
    try {
      await doDeploy()
      toast.success("Changes deployed successfully.", { richColors: true })
    } catch (e) {
      let description: string | undefined = undefined
      if (e instanceof HttpError) {
        const json = e.details as ValidationError | undefined
        description = json?.message
      }
      toast.error("There was an unexpected error deploying your changes.", { richColors: true, description })
    }
  }

  return (
    <div className={cn("bg-input-light z-50 flex h-9 items-center gap-1 rounded-md p-1", className)}>
      {previewingChanges ? (
        <>
          <Button
            variant="ghost"
            className="size-7"
            onClick={() => {
              onClosePreview?.()
            }}
            title="Back to editor"
            aria-label="Back to editor"
          >
            <ChevronLarge className="-rotate-90" />
          </Button>
          <div className="flex items-center gap-[1px]">
            <OnSaveDialog
              onClose={(confirmed) => {
                if (!confirmed) {
                  return
                }
                onSave?.()
              }}
            >
              <Button
                variant="default"
                className="h-7"
                disabled={!enabled}
                aria-label="validate and save changes to server"
              >
                {highestErrorLevel === "error" && <div className="size-2 rounded-full bg-red-500" />}
                <Loader2 className={cn("hidden animate-spin", (isSaving || isValidating) && "inline")} />{" "}
                {isValidating ? "Review Changes" : "Save Changes"}
              </Button>
            </OnSaveDialog>
          </div>
        </>
      ) : (
        <Button
          variant="default"
          className="h-7"
          onClick={onPreview}
          disabled={isValidating || !isDirty}
          aria-label="review changes"
        >
          <Loader2 className={cn("hidden animate-spin", isValidating && "inline")} /> Review Changes
        </Button>
      )}
      <OnSaveDialog
        title="Deploy changes"
        description={
          <>
            <p className="mb-2">The current state of the configuration as displayed will be deployed to the server.</p>
            <p>Are you sure you want to perform this operation?</p>
          </>
        }
        confirmText="Deploy"
        onClose={(confirmed) => void onConfirmDeploy(confirmed)}
      >
        <Button variant="outline" disabled={isDeploying || isDirty} className="h-7" aria-label="Deploy changes">
          <Loader2 className={cn("hidden animate-spin", isDeploying && "inline")} /> Deploy
        </Button>
      </OnSaveDialog>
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
  description = (
    <>
      <p className="mb-2">
        The current set of changes will be saved to storage. A deploy operation will be required to activate the new
        configuration state.
      </p>
      <p>Are you sure you want to save changes?</p>
    </>
  ),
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
                onClose(true)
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
