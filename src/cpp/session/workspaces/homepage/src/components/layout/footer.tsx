import { useEffect } from "react"
import { toast as sonnerToast } from "sonner"
import { useShallow } from "zustand/shallow"
import { docUrlWorkbenchLicenses } from "@/lib/utils/urls"
import { useSettingsStore } from "@/lib/settings/settings_store"
import { ONE_WEEK_MS } from "@/lib/constants"

export const Footer = ({
  debugBuild,
  copyrightYear,
  commit,
  version,
  releaseName,
  userLimitStatus
}: {
  debugBuild: boolean
  copyrightYear: string
  commit: string
  version: string
  releaseName: string
  userLimitStatus: number
}) => {
  const { dismissed, setDismissed } = useSettingsStore(
    useShallow((state) => ({
      dismissed: state.dismissedUserLimitToast,
      setDismissed: state.setDismissedUserLimitToast
    }))
  )

  // Show a toast notification if the user limit status is reached or exceeded.
  useEffect(() => {
    // Default options
    const options = {
      id: "user-limit-status",
      description: "Contact your Posit Workbench administrator to request an increase.",
      duration: Infinity,
      richColors: true
    }

    if (userLimitStatus === 0) {
      // If the user dismissed the toast less than a week ago, do not show it again.
      const showIfDismissedBefore = Date.now() - ONE_WEEK_MS
      if (dismissed > showIfDismissedBefore) {
        return
      }

      sonnerToast.warning("User limit has been reached for this license.", {
        ...options,
        closeButton: true,
        onDismiss: () => setDismissed(Date.now())
      })
    } else if (userLimitStatus >= 1) {
      sonnerToast.error("User limit has been exceeded for this license.", {
        ...options,
        dismissible: false
      })
    }
  }, [userLimitStatus, dismissed, setDismissed])

  const shortCommit = commit.slice(0, 8)
  return (
    <div className="relative flex flex-col justify-between gap-4 px-8 py-4 sm:flex-row">
      <div>
        Posit Workbench {version}, “{releaseName}” ({shortCommit}){debugBuild && <span> - DEBUG</span>}.
      </div>
      <div>
        <a href="https://posit.co">&copy; 2009 &ndash; {copyrightYear} Posit Software, PBC</a>
        <span>&nbsp;|&nbsp;</span>
        <a href={docUrlWorkbenchLicenses(version)}>Licenses</a>
      </div>
    </div>
  )
}
