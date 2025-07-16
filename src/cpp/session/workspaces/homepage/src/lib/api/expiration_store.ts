import { createStore, useStore } from "zustand"
import { useContext } from "react"
import type { SessionExpirationData } from "./types"
import type { ZodModel, ZodSessionLastSeen } from "./schemas"
import { ExpirationMonitorContext } from "./expiration_provider"

export interface ExpirationStoreState {
  expirations: Map<string, SessionExpirationData>
}

export interface ExpirationStoreActions {
  updateExpirations: (lastSeenData: ZodSessionLastSeen[], model: ZodModel) => void
  removeExpirations: (sessionIds: string[]) => void
}

export type ExpirationStore = ExpirationStoreState & ExpirationStoreActions

/**
 * Zustand store for monitoring session expirations.
 */
export const createExpirationStore = () =>
  createStore<ExpirationStore>()((set) => ({
    expirations: new Map(),
    updateExpirations: (lastSeenData: ZodSessionLastSeen[], model: ZodModel) =>
      set((state) => {
        const newExpirationData = new Map<string, SessionExpirationData>(state.expirations)
        const workbenchTimeoutMs = getWorkbenchTimeoutMs(model)
        const lastSeenMap = new Map<string, ZodSessionLastSeen>()

        const modelIds = new Set(model.sessions.map((s) => s.id))
        const existingIds = new Set(state.expirations.keys())
        // need to remove any sessions that are no longer in the model
        for (const sessionId of existingIds.difference(modelIds)) {
          newExpirationData.delete(sessionId)
        }

        for (const lastSeen of lastSeenData) {
          // set up response - ids are full ids and need to be pared back down to short ids
          lastSeen.sessionId = lastSeen.sessionId.slice(-8)
          lastSeenMap.set(lastSeen.sessionId, lastSeen)
        }

        // check model sessions against the timeout data
        for (const session of model.sessions) {
          const update = lastSeenMap.get(session.id)

          // sessions that have no lastSeen information should not be monitored
          if (!update?.lastSeen) {
            newExpirationData.delete(session.id)
            continue
          }

          const timeoutMs = workbenchTimeoutMs.get(session.workbench ?? "")
          // ignore workbenches that are not in the model or not configured for expiration
          // (0 = no expiration)
          if (!timeoutMs) {
            newExpirationData.delete(session.id)
            continue
          }

          const expiration = update.lastSeen + timeoutMs

          newExpirationData.set(session.id, {
            sessionId: session.id,
            workbench: session.workbench,
            timeout: timeoutMs,
            expirationTime: expiration
          })
        }

        return { expirations: newExpirationData }
      }),
    removeExpirations: (sessionIds: string[]) =>
      set((state) => {
        const newExpirations = new Map(state.expirations)
        sessionIds.forEach((sessionId) => {
          newExpirations.delete(sessionId)
        })
        return { expirations: newExpirations }
      })
  }))

export const useExpirationData = (sessionId?: string): SessionExpirationData | undefined => {
  const expirationStore = useExpirationStore((state) => state.expirations)
  if (!sessionId) {
    return undefined
  }
  return expirationStore.get(sessionId)
}

export const getWorkbenchTimeoutMs = (model?: ZodModel) => {
  const workbenchTimeoutHours = new Map<string, number>()
  if (!model?.workbench_session_timeout_kill_hours) {
    return workbenchTimeoutHours
  }

  for (const workbench in model.workbench_session_timeout_kill_hours) {
    const value = model.workbench_session_timeout_kill_hours[workbench] * 1000 * 60 * 60 // to ms
    workbenchTimeoutHours.set(workbench, value)
  }

  return workbenchTimeoutHours
}

export const sessionExpirationsNeedUpdate = (expirationData: Map<string, SessionExpirationData>, model?: ZodModel) => {
  const now = Date.now()
  const needsUpdate = new Set<string>()
  const workbenchTimeoutMs = getWorkbenchTimeoutMs(model)
  for (const session of model?.sessions ?? []) {
    if (!session.workbench) {
      continue
    }
    const expiration = expirationData.get(session.id)
    if (!expiration) {
      // check whether the workbench is configured for expiration
      // and whether the creation time is recent enough to be monitored
      const workbenchTimeout = workbenchTimeoutMs.get(session.workbench)
      if (!workbenchTimeout) {
        continue
      }

      const t15 = 1000 * 60 * 15

      // if the session is 15 minutes away from the timeout, then it should be monitored
      // if session is older than 75 percent of the timeout, then it should be monitored
      if (now - session.created < Math.min(workbenchTimeout - t15, workbenchTimeout * 0.75)) {
        continue
      }
      needsUpdate.add(session.id)
      continue
    }

    if (!expiration.expirationTime) {
      continue
    }

    const diff = expiration.expirationTime - now
    if (diff < 1000 * 60 * 5) {
      needsUpdate.add(expiration.sessionId)
    }
  }

  return Array.from(needsUpdate)
}

export const useExpirationStore = <T>(selector: (state: ExpirationStore) => T) => {
  const context = useContext(ExpirationMonitorContext)

  if (context === undefined) throw new Error("useExpirationStore must be used within a ExpirationMonitorProvider")

  return useStore(context, selector)
}
