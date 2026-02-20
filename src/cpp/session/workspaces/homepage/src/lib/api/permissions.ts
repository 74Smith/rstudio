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
export const canShutdownSession = (_session: ZodSession): boolean => {
  return true
}
