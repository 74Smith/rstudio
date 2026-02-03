import type { ZodJob, ZodSession } from "./api/schemas"
import { formatSize } from "./utils"
import { isSessionJobActive } from "./utils/model"
import { pluralize } from "./utils/pluralize"
import { RStudio } from "./workbenches"
import { diagnostics } from "./diagnostics"

export type StatusColor = "grey50" | "gold" | "orange-super-pale" | "red-orange" | "red" | "med-blue" | "olive"

export interface SessionState {
  name: string
  title: string
  description: string
  interactionEnabled: boolean
  navigationEnabled: boolean
  decoration?: string
}

/**
 * Computes the sessionStatus based on information within the session itself, as well
 * as the "launcher" and "suspending" flags
 *
 * @param session - the session object used for status calculation
 */
export function mapSessionToStatus(
  session: ZodSession,
  jobs: ZodJob[] = []
): SessionState & {
  color: StatusColor
  promptRequired: boolean
} {
  const { activity_state = "" } = session
  const activityState = activity_state.toLowerCase()

  const result: SessionState & {
    color: StatusColor
    promptRequired: boolean
  } = {
    name: activityState || "launching",
    title: "",
    description: "",
    color: "grey50",
    promptRequired: true,
    interactionEnabled: true,
    navigationEnabled: false,
    decoration: ""
  }

  switch (activityState) {
    case "resume":
    case "resuming":
      result.title = "Resuming"
      result.color = "gold"
      result.description = "The session is currently being resumed. Large sessions could take a while to resume."
      result.interactionEnabled = false
      break
    case "suspend":
    case "suspending":
    case "saved":
      result.name = "suspending"
      result.color = "orange-super-pale"
      result.description = "The session is currently suspending to disk."
      result.interactionEnabled = false
      break
    case "shutdown":
    case "shutting_down":
    case "destroy_pending":
    case "ended":
      result.name = "shutting_down"
      result.title = "Shutting down"
      result.color = "red-orange"
      result.description = "The session is shutting down."
      result.interactionEnabled = false
      break
    case "kill":
    case "quitting":
      result.name = "quitting"
      result.color = "red"
      result.description = "The session is being forcefully quit."
      result.interactionEnabled = false
      break
    case "launch":
    case "launching":
      result.name = "launching"
      result.color = "med-blue"
      result.description = "The session is starting up"
      result.interactionEnabled = false
      break
    case "starting":
      result.color = "med-blue"
      result.description = "The session is starting up"
      result.interactionEnabled = false
      break
    case "pending": {
      const pendingJobsCount = jobs.filter((j) => j.status === "Pending").length
      const pendingMsg =
        pendingJobsCount > 0
          ? ` ${pendingJobsCount.toString(10)} ${pluralize(pendingJobsCount, "process is", "processes are")} in a pending state.`
          : ""
      const statusMsgCount = jobs.filter((j) => !!j.statusMessage).length
      const statusMsg =
        statusMsgCount > 0
          ? ` ${statusMsgCount.toString(10)} ${statusMsgCount === 1 ? "process has as a diagnostic message" : "processes have diagnostic messages"}.`
          : ""
      result.color = "gold"
      result.description = ["The session is starting up.", pendingMsg, statusMsg].join("")
      result.navigationEnabled = true
      if (statusMsgCount > 0) {
        result.decoration = "warning"
      }
      break
    }
    case "running":
      if (session.executing) {
        result.title = "Executing"
        result.color = "olive"
        result.description = "The session is actively executing R code. The console is busy."
        // only allow direct link opening of launcher sessions if already active, otherwise we need to prompt
        result.promptRequired = false
      } else {
        result.title = "Active"
        result.color = "med-blue"
        result.description = "The session is running."
        result.promptRequired = false
      }
      result.navigationEnabled = true
      break
    case "suspended": {
      const suspendMsg = session.suspend_size ? ` (${formatSize(session.suspend_size)}).` : "."
      result.title = "Suspended"
      result.color = "orange-super-pale"
      result.description = ["The session is suspended to disk", suspendMsg].join("")
      result.navigationEnabled = true
      break
    }
    case "killed":
    case "failed":
      result.name = "failed"
      result.color = "red-orange"
      result.description = "An error has caused this session to fail unexpectedly."
      result.navigationEnabled = true
      break
    case "canceled":
      result.color = "red-orange"
      result.description = "This session has been canceled "
      result.navigationEnabled = true
      break
    case "finished":
      result.color = "olive"
      result.description = "All processes are finished for this session."
      // RStudio sessions can be resumed from the finished state
      result.navigationEnabled = session.workbench === RStudio ? true : false
      result.interactionEnabled = session.workbench === RStudio ? true : false
      break
  }

  if (!result.title) {
    result.title = result.name[0].toUpperCase() + result.name.slice(1)
  }

  // we can't trust the session status is accurate, so we gate-keep
  // session "promptRequired" with this active job check here.
  const jobActive = isSessionJobActive({ jobs }, session.id)
  if (!jobActive) {
    result.promptRequired = true
  }

  diagnostics.log("SESSION_STATUS", activity_state)

  return result
}

export interface JobState {
  name: string
  title: string
  description: string
  decoration?: string
}

export function mapJobToStatus(job: ZodJob): JobState & {
  color: StatusColor
} {
  const result: JobState & { color: StatusColor } = {
    name: job.status,
    title: "",
    description: "",
    color: "grey50"
  }

  switch (job.status.toLowerCase()) {
    case "canceled":
      result.description = "The process was canceled by the user before it began to run."
      result.color = "red-orange"
      break
    case "failed":
      result.description = `The process could not be launched due to an error. 
    This status does not refer to processes that have exited with a non-zero exit code.`
      result.color = "red"
      break
    case "finished":
      if (typeof job.exitCode !== "number") {
        result.description = `Finished executing.`
      } else {
        result.description = `Finished executing with exit code ${job.exitCode.toString(10)}.`
      }
      result.color = "olive"
      if (![0, 100, 101, 102].includes(job.exitCode ?? 0)) {
        result.color = "gold"
      }
      break
    case "killed":
      result.description = "The process was forcibly killed while it was running."
      result.color = "red-orange"
      break
    case "pending":
      result.description =
        "The process was successfully submitted to the scheduling system but has not started running yet."
      result.color = "gold"
      break
    case "running":
      result.description = "The process is currently running."
      result.color = "med-blue"
      break
    case "suspended":
      result.description = "The process was running, but execution was paused and may be resumed at a later time."
      result.color = "orange-super-pale"
      break
  }

  if (!result.title) {
    result.title = result.name[0].toUpperCase() + result.name.slice(1)
  }
  return result
}
