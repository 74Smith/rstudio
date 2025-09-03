import { Workbenches, workbenchName, type Workbench } from "../workbenches"
import { getJobsForSession } from "./session_jobs"
import type { ZodJob, ZodModel, ZodSession } from "@/lib/api/schemas"

export function getUsername(model?: Pick<ZodModel, "userDisplayName" | "username">): string {
  const username = model?.userDisplayName ?? model?.username

  // Fallback to "User" if none or is blank
  if (!username) {
    return "User"
  }

  return username
}

const defaultPrefix = (workbench: Workbench) => {
  return `${workbenchName(workbench)} Session`
}

export function getDefaultNames(model: {
  sessions: Pick<ZodSession, "label" | "display_name" | "workbench">[]
}): Map<Workbench, string> {
  const maxVals = new Map<Workbench, number>(Workbenches.map((wb) => [wb, 0]))

  // figure out the highest index of any sessions that have a name matching their respective default
  for (const session of model.sessions) {
    if (!session.workbench) {
      continue
    }

    // match on a regexp that includes any numerals at the end
    const reg = new RegExp(`^${defaultPrefix(session.workbench)} (?<val>[1-9][0-9]*)$`)

    // this count return null if a session name without an index is present e.g.
    // "RStudio Pro Session"
    const matches = reg.exec(session.label ?? session.display_name)

    // fallback to 1 if NaN (no match)
    const val = Number(matches?.groups?.val) || 1
    const existingVal = maxVals.get(session.workbench) ?? 0
    if (val >= existingVal) {
      // increment by one to actually de-dupe the value
      maxVals.set(session.workbench, val + 1)
    }
  }

  return new Map(
    Array.from(maxVals.entries()).map(([wb, val]) => [wb, `${defaultPrefix(wb)}${val ? ` ${val.toString(10)}` : ""}`])
  )
}

export function isSessionJobActive(model: { jobs: ZodJob[] }, sessionId: string) {
  return getJobsForSession(sessionId, model.jobs).some((job) => ["Pending", "Running"].includes(job.status))
}
