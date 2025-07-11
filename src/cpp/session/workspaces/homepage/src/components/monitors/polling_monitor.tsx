import { useEffect, useRef, useState } from "react"

import { toast as sonnerToast } from "sonner"
import { LoadingSpinner } from "../icons/loading_spinner"
import {
  AlertDialog,
  AlertDialogAction,
  AlertDialogCancel,
  AlertDialogContent,
  AlertDialogDescription,
  AlertDialogFooter,
  AlertDialogHeader,
  AlertDialogTitle
} from "../ui/alert_dialog"
import { usePollingModel } from "@/lib/api/queries"
import { usePollingStore } from "@/lib/api/polling_store"

const PollingAlertDialog = ({ open, onOpenChange }: { open: boolean; onOpenChange: (open: boolean) => void }) => {
  const { refetch } = usePollingModel()
  const retryDelay = usePollingStore((state) => state.retryDelay)
  const lastErrorAt = usePollingStore((state) => state.lastErrorAt)
  const isQuerying = usePollingStore((state) => state.isQuerying)

  // Calculate the time until the next retry
  let seconds = 0
  if (lastErrorAt) {
    const retryAt = lastErrorAt + retryDelay
    const now = new Date().getTime()

    const distance = Math.max(retryAt - now, 0)
    seconds = Math.floor(distance / 1000)
  }

  // Force rerender every second to update the countdown
  const [_, forceRefresh] = useState({})
  useEffect(() => {
    const timeout = setInterval(() => {
      forceRefresh({})
    }, 1000)

    return () => clearInterval(timeout)
  }, [])

  return (
    <AlertDialog open={open} onOpenChange={onOpenChange}>
      <AlertDialogContent>
        <AlertDialogHeader>
          <AlertDialogTitle>Disconnected from Workbench</AlertDialogTitle>
          <AlertDialogDescription>
            The server cannot be reached. Retrying {isQuerying ? "..." : `in ${seconds.toString()} seconds...`}
          </AlertDialogDescription>
        </AlertDialogHeader>
        <AlertDialogFooter>
          <AlertDialogCancel
            disabled={isQuerying}
            onClick={(event) => {
              event.preventDefault()
              refetch()
            }}
            className="cursor-pointer"
          >
            {isQuerying && <LoadingSpinner className="inline" />}
            Retry Now
          </AlertDialogCancel>
          <AlertDialogAction className="cursor-pointer">Close</AlertDialogAction>
        </AlertDialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  )
}

/**
 * PollingMonitor is a component that monitors the polling state of the model.
 * It will show a warning if there is an error fetching the model after a brief period of time.
 * It will show a serious error if the error persists for a longer period of time.
 */
export function PollingMonitor({
  timeoutWarning = 10_000, // 10 seconds
  timeoutError = 30_000 // 30 seconds
}: {
  timeoutWarning?: number
  timeoutError?: number
}) {
  const modelLastErrorAt = usePollingStore((state) => state.lastErrorAt)

  // `refs` to store timeout
  const warningTimeout = useRef<NodeJS.Timeout>(null)
  const errorTimeout = useRef<NodeJS.Timeout>(null)

  const showErrorRef = useRef<boolean>(false)
  const [showError, setShowError] = useState<boolean>(false)

  useEffect(() => {
    showErrorRef.current = showError
  }, [showError])

  const onOpenChange = (open: boolean) => {
    setShowError(open)

    // If the dialog is closing, clear any timeouts to reopen it.
    if (!open && warningTimeout.current) {
      clearTimeout(warningTimeout.current)
    }
  }

  useEffect(() => {
    // If there is no error, clear timeouts and ref
    if (modelLastErrorAt === undefined) {
      if (warningTimeout.current) {
        clearTimeout(warningTimeout.current)
        warningTimeout.current = null
      }
      if (errorTimeout.current) {
        clearTimeout(errorTimeout.current)
        errorTimeout.current = null
      }

      setShowError(false)
      sonnerToast.dismiss("model-error")
      return
    }

    // Queue up the warning
    warningTimeout.current ??= setTimeout(() => {
      // Clean up the timeout
      warningTimeout.current = null

      // If the error dialog is already open, don't show the warning
      if (showErrorRef.current) {
        return
      }

      sonnerToast.error("The server cannot be reached. Attempting to reconnect...", {
        id: "model-error",
        duration: Infinity
      })
    }, timeoutWarning)

    // Queue up the error
    errorTimeout.current ??= setTimeout(() => {
      // Cleanup the timeout
      errorTimeout.current = null

      // Show the error dialog
      setShowError(true)

      // Dismiss the warning toast
      sonnerToast.dismiss("model-error")

      // Clear the warning timeout just in case
      if (warningTimeout.current) {
        clearTimeout(warningTimeout.current)
        warningTimeout.current = null
      }
    }, timeoutError)
  }, [modelLastErrorAt, timeoutError, timeoutWarning])

  return <PollingAlertDialog open={showError} onOpenChange={onOpenChange} />
}
