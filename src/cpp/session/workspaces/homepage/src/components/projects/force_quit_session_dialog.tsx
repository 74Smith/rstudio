import { useState } from "react"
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
import type { ZodSession } from "@/lib/api/schemas"
import { useKillSession } from "@/lib/api/mutations"
import { log } from "@/lib/logging"

export function ForceQuitSessionDialog({
  session,
  defaultOpen = false
}: {
  session: ZodSession
  defaultOpen?: boolean
}) {
  const [open, onOpenChange] = useState(defaultOpen)
  const { mutateAsync, isPending } = useKillSession()

  return (
    <Dialog open={open} onOpenChange={onOpenChange}>
      <DialogTrigger asChild>
        <Button variant="secondary" disabled={isPending} className="mt-4" data-testid="force-quit-session-button">
          Force quit
        </Button>
      </DialogTrigger>
      <DialogContent>
        <DialogHeader>
          <DialogTitle className="text-lg">
            <strong>Force Quit</strong>
          </DialogTitle>
          <DialogDescription>Forcefully quit an unresponsive session</DialogDescription>
        </DialogHeader>
        This operation is destructive and may result in an unpredictable state. Use with caution.
        <DialogFooter>
          <DialogClose asChild>
            <Button data-testid="cancel-force-quit-button">Cancel</Button>
          </DialogClose>
          <Button
            variant="secondary"
            data-testid="confirm-force-quit-button"
            onClick={async () => {
              try {
                await mutateAsync(session)
                onOpenChange(false)
              } catch (error) {
                toast({
                  title: "Failed to force quit session",
                  description: "There was an unexpected error attempting to force quit the session."
                })
                log.error(error)
              }
            }}
            disabled={isPending}
          >
            {isPending && <LoadingSpinner />}
            Force Quit
          </Button>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  )
}
