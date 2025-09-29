import { useState } from "react"
import { CloseFolderIcon } from "../icons/close_folder"
import { LoadingSpinner } from "../icons/loading_spinner"
import { Button } from "../ui/button"
import {
  Dialog,
  DialogClose,
  DialogContent,
  DialogDescription,
  DialogFooter,
  DialogHeader,
  DialogTitle,
  DialogTrigger
} from "../ui/dialog"
import { toast } from "../toasts/toast"
import { useRemoveProject } from "@/lib/api/mutations"
import { log } from "@/lib/logging"

export function RemoveProjectButton({
  projectId,
  projectName,
  defaultOpen = false
}: {
  projectId: string
  projectName: string
  defaultOpen?: boolean
}) {
  const [open, onOpenChange] = useState(defaultOpen)

  const { mutateAsync, isPending } = useRemoveProject(projectId)

  return (
    <Dialog open={open} onOpenChange={onOpenChange}>
      <DialogTrigger asChild>
        <Button variant="ghost" size="sm" className="opacity-70 group-hover:opacity-100">
          {isPending ? <LoadingSpinner className="size-4" /> : <CloseFolderIcon />}
          Remove
        </Button>
      </DialogTrigger>
      <DialogContent className="sm:max-w-[calc(100%-2rem)] lg:max-w-[94ch]">
        <DialogHeader>
          <DialogTitle>{`Remove project "${projectName}"`} </DialogTitle>
          <DialogDescription>Remove a project from the homepage</DialogDescription>
        </DialogHeader>
        <p>
          The project folder and its files will still remain on the file system, but it must be re-opened in a session
          to access from the homepage.
        </p>
        <p>Are you sure you want to continue?</p>
        <DialogFooter>
          <DialogClose asChild>
            <Button variant="secondary">Cancel</Button>
          </DialogClose>
          <Button
            disabled={isPending}
            onClick={async () => {
              try {
                await mutateAsync()
                onOpenChange(false)
              } catch (error) {
                toast({
                  title: "Failed to remove the project",
                  description: "There was an unexpected error attempting to remove the project."
                })
                log.error(error)
              }
            }}
          >
            {isPending && <LoadingSpinner className="size-4" />}
            Remove
          </Button>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  )
}
