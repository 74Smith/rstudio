import type { ZodSession } from "@/lib/api/schemas"
import { RStudio } from "@/lib/workbenches"

/**
 * Returns whether the session can be suspended.
 */
export const canSuspendSession = (session: ZodSession): boolean => {
  return (
    session.activity_state !== undefined &&
    session.workbench === RStudio &&
    !["suspending", "suspended"].includes(session.activity_state)
  )
}

export const canResumeSession = (session: ZodSession): boolean => {
  return (
    session.activity_state !== undefined &&
    session.workbench === RStudio &&
    ["suspended"].includes(session.activity_state)
  )
}

/**
 * Returns whether the session can be shut down.
 */
export const canShutdownSession = (session: ZodSession): boolean => {
  return (
    session.activity_state !== undefined &&
    ![
      "shutting_down", // transition state
      "shutdown", // terminal state: however API should never return a Session in this state.
      // TOOD: legacy predicates. Need to determine which we should keep.
      // "finished" was a legacy predicate, but it prevented the user from quitting Jupyter sessions so it was removed.
      "killed",
      // "failed", /* you actually are allowed to shutdown a failed session */
      "canceled"
    ].includes(session.activity_state)
  )
}
