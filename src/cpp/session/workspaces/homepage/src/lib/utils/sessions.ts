import type { ZodModel } from "../api/schemas"
import { isJobTerminal } from "./jobs"
import { getJobsForSession } from "./session_jobs"

export const isSessionTerminal = (status: string): boolean => {
  return !["resume", "resuming", "launch", "launching", "starting", "pending", "running"].includes(status)
}

/**
 * Identify any sessions that are no longer "fresh" given a list of existing fresh sessions and the current model.
 *
 * A session is considered no longer fresh if one of the following is true:
 * 1. Session is terminal
 * 2. Has jobs and they are all terminal
 * 3. Session is no longer in the model
 */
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
