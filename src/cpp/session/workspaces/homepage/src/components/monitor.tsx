import { useEffect } from "react"
import { usePollingModel } from "@/lib/api/queries"
import type { ZodSession } from "@/lib/api/schemas"

import rstudioLogo from "@/components/icons/logoRStudioIcon.svg"
import jupyterLabLogo from "@/components/icons/jupyterLab.svg"
import vsCodeLogo from "@/components/icons/vsCode.svg"
import positronLogo from "@/components/icons/positron.svg"
import jupyterNotebookIcon from "@/components/icons/jupyterNotebook.svg"
import { RStudio, JupyterLab, VSCode, JupyterNotebook } from "@/lib/workbenches"
import { useSettingsStore } from "@/lib/settings/settings_store"
import { ROOT } from "@/lib/api/api_client"

function showBrowserNotification(sessions: ZodSession[]): string[] {
  const monitorStates = ["running", "canceled", "killed", "failed", "finished"]

  const result: string[] = []

  for (const session of sessions) {
    if (!session.activity_state || !monitorStates.includes(session.activity_state)) {
      continue
    }

    // Notify the user about the new sessions
    // we're assuming these have already been filtered correctly
    const failed = session.activity_state !== "running"

    let icon: string
    switch (session.workbench) {
      case JupyterLab:
        icon = jupyterLabLogo
        break
      case JupyterNotebook:
        icon = jupyterNotebookIcon
        break
      case VSCode:
        icon = vsCodeLogo
        break
      case RStudio:
        icon = rstudioLogo
        break
      default:
        icon = positronLogo
    }

    const notification = new Notification(`Workbench Session ${failed ? "Failed to Start" : "Ready"}`, {
      body: `"${session.display_name}" ${failed ? "did not start correctly" : "is now ready"}.`,
      icon: icon,
      tag: "posit-workbench"
    })
    result.push(session.id)
    notification.onclick = () => {
      window.focus()
      history.pushState({}, "", ROOT)
    }
  }
  return result
}

export function Monitor() {
  const { data: model } = usePollingModel()

  const notifyForSessions = useSettingsStore((state) => state.notifyForSessions)
  const clearNotifyForSessions = useSettingsStore((state) => state.clearNotifyForSessions)

  useEffect(() => {
    if (model) {
      if (notifyForSessions.size > 0) {
        const sessions = model.sessions.filter((session) => notifyForSessions.has(session.id))

        clearNotifyForSessions(showBrowserNotification(sessions))
      }
    }
  }, [model])

  return null
}
