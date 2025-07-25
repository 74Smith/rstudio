import { useEffect, useState } from "react"
import { usePollingModel } from "@/lib/api/queries"
import type { ZodModel, ZodSession } from "@/lib/api/schemas"

import jupyterLabLogo from "@/components/icons/jupyterLab.svg"
import jupyterNotebookIcon from "@/components/icons/jupyterNotebook.svg"
import rstudioLogo from "@/components/icons/logoRStudioIcon.svg"
import positronLogo from "@/components/icons/positron.svg"
import vsCodeLogo from "@/components/icons/vsCode.svg"
import { abnormalExitsToast } from "@/components/toasts/toast"
import { ROOT } from "@/lib/api/api_client"
import { useSettingsStore } from "@/lib/settings/settings_store"
import { abnormalExits, isJobTerminal } from "@/lib/utils/jobs"
import { getJobsForSession } from "@/lib/utils/session_jobs"
import { isSessionTerminal } from "@/lib/utils/sessions"
import { JupyterLab, JupyterNotebook, RStudio, VSCode } from "@/lib/workbenches"
import { mapSessionToStatus, type SessionState } from "@/lib/status"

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

export function cleanupFreshSessions(
  sessionIds: string[] | Set<string>,
  model: Pick<ZodModel, "sessions" | "jobs">
): string[] {
  const cleanup = new Set<string>()
  const ids = new Set<string>(sessionIds)

  for (const session of model.sessions) {
    // first check the session activity state
    if (session.activity_state && isSessionTerminal(session.activity_state)) {
      cleanup.add(session.id)
      continue
    }

    // sessions that only have terminal jobs are not considered fresh and should be cleaned up
    // "every" returns true if the jobs list is empty - so the extra length check is required
    // sessions are guaranteed to be fresh if they have no jobs associated with them
    const jobs = getJobsForSession(session.id, model.jobs)
    if (jobs.length && jobs.every((job) => isJobTerminal(job.status))) {
      cleanup.add(session.id)
    }
  }
  // clean up any fresh sessions that are no longer in the model
  // (any ids not in the intersection set of current sessions and fresh sessions)
  for (const sessionId of ids.difference(new Set(model.sessions.map((s) => s.id)))) {
    cleanup.add(sessionId)
  }

  return [...cleanup]
}

export function Monitor() {
  const { data: model } = usePollingModel()

  const statusUpdateVerbosity = useSettingsStore((state) => state.statusUpdateVerbosity)
  const notifyForSessions = useSettingsStore((state) => state.notifyForSessions)
  const clearNotifyForSessions = useSettingsStore((state) => state.clearNotifyForSessions)
  const freshSessions = useSettingsStore((state) => state.freshSessions)
  const markSessionUsed = useSettingsStore((state) => state.markSessionUsed)
  const abnormalExitsLastChecked = useSettingsStore((state) => state.abnormalExitsLastChecked)

  const [sessionStatuses, setSessionStatuses] = useState<Map<string, SessionState>>(new Map())
  const [sessionStatusLines, setSessionStatusLines] = useState<[number, number, string[]][]>([])
  const [index, setIndex] = useState(0)

  useEffect(() => {
    if (model) {
      if (statusUpdateVerbosity === "off") {
        setSessionStatusLines((value) => (value.length === 0 ? value : []))
        setSessionStatuses((value) => (value.size === 0 ? value : new Map()))
      } else {
        // diff current model to previous states to find changes in statuses
        const lines: string[] = []
        for (const session of model.sessions) {
          const lastState = sessionStatuses.get(session.id)
          const currentState = mapSessionToStatus(session)
          // counts if there was no previous state
          // we don't need to worry about attempting to handle the case where the
          // session is removed from the model
          if (!lastState || lastState.title !== currentState.title) {
            lines.push(`${session.display_name} is ${mapSessionToStatus(session).title}`)
          }
        }
        if (lines.length) {
          setSessionStatusLines((prev) => [[index, Date.now(), lines], ...prev.slice(0, 9)])
          setIndex((prev) => prev + 1)
        }

        // always updated the map directly from the session to ensure that deleted sessions
        // are cleaned from the map as well
        setSessionStatuses(new Map(model.sessions.map((session) => [session.id, mapSessionToStatus(session)])))
      }

      if (notifyForSessions.size > 0) {
        const sessions = model.sessions.filter((session) => notifyForSessions.has(session.id))

        clearNotifyForSessions(showBrowserNotification(sessions))
      }
      cleanupFreshSessions(freshSessions, model).forEach(markSessionUsed)

      const abnormalJobIds = abnormalExits(model.jobs, abnormalExitsLastChecked)
      if (abnormalJobIds.length > 0) {
        abnormalExitsToast({ id: "abnormal-exits-toast", jobIds: abnormalJobIds })
      }
    }
  }, [model])

  return statusUpdateVerbosity !== "off" ? (
    <section
      aria-live={statusUpdateVerbosity}
      className="absolute size-0 overflow-hidden opacity-0"
      aria-relevant="additions"
      aria-atomic="false"
    >
      {sessionStatusLines.map(([rand, ts, lines]) => (
        <div key={rand} data-timestamp={ts}>
          {lines.map((line, index) => (
            <p key={index}>{line}</p>
          ))}
        </div>
      ))}
    </section>
  ) : null
}
