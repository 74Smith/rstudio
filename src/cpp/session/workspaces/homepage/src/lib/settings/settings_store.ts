import { create } from "zustand"
import { createJSONStorage, persist } from "zustand/middleware"

export type Theme = "dark" | "light" | "system" | "posit" | "high_contrast"

export interface SettingsState {
  autoJoin: boolean
  sessionNotify: boolean
  launcherShowAdvanced: boolean
  statusUpdateVerbosity: "off" | "polite"
  theme: Theme

  notifyForSessions: Set<string>

  freshSessions: Set<string>
  abnormalExitsLastChecked: number

  dismissedUserLimitToast: number
}

export interface SettingsActions {
  setAutoJoin: (autoJoin: boolean) => void
  setSessionNotify: (sessionNotify: boolean) => void
  setLauncherShowAdvanced: (advanced: boolean) => void
  setStatusUpdateVerbosity: (verbosity: SettingsState["statusUpdateVerbosity"]) => void
  setTheme: (theme: Theme) => void

  setNotifyForSessions: (ids: string[]) => void
  clearNotifyForSessions: (ids: string[]) => void

  markSessionFresh: (id: string) => void
  markSessionUsed: (id: string) => void
  setAbnormalExitsLastChecked: (timestamp?: number) => void

  setDismissedUserLimitToast: (timestamp?: number) => void
}

export type SettingsStore = SettingsState & SettingsActions

/**
 * Zustand store for managing the theme.
 */
export const useSettingsStore = create<SettingsStore>()(
  persist(
    (set) => ({
      theme: "system",
      autoJoin: true,
      sessionNotify: false,
      launcherShowAdvanced: false,
      notifyForSessions: new Set<string>(),
      statusUpdateVerbosity: "off",
      freshSessions: new Set<string>(),
      abnormalExitsLastChecked: Date.now(),
      dismissedUserLimitToast: 0,
      setAutoJoin: (autoJoin) => {
        set((_state) => ({ autoJoin }))
      },
      setTheme: (theme) => {
        set((_state) => ({ theme }))
      },
      setSessionNotify: (sessionNotify) => {
        set((_state) => ({ sessionNotify }))
      },
      setLauncherShowAdvanced: (launcherShowAdvanced) => {
        set((_state) => ({ launcherShowAdvanced }))
      },
      setStatusUpdateVerbosity: (statusUpdateVerbosity) => {
        set((_state) => ({ statusUpdateVerbosity }))
      },
      setNotifyForSessions: (ids) =>
        set((state) => ({
          notifyForSessions: new Set([...ids, ...state.notifyForSessions])
        })),
      clearNotifyForSessions: (ids) =>
        set((state) => {
          const newSet = new Set(state.notifyForSessions)
          ids.forEach((id) => newSet.delete(id))
          return { notifyForSessions: newSet }
        }),
      markSessionFresh: (id) =>
        set((state) => ({
          freshSessions: new Set(state.freshSessions).add(id)
        })),
      markSessionUsed: (id) =>
        set((state) => {
          const newSet = new Set(state.freshSessions)
          newSet.delete(id)
          return { freshSessions: newSet }
        }),
      setAbnormalExitsLastChecked: (timestamp = Date.now()) =>
        set(() => ({
          abnormalExitsLastChecked: timestamp
        })),
      setDismissedUserLimitToast(timestamp) {
        set(() => ({
          dismissedUserLimitToast: timestamp
        }))
      }
    }),
    {
      name: "settings-storage",
      partialize: (state) => {
        // only persist the settings that are not derived from the Notification API
        return {
          autoJoin: state.autoJoin,
          sessionNotify: state.sessionNotify,
          launcherShowAdvanced: state.launcherShowAdvanced,
          statusUpdateVerbosity: state.statusUpdateVerbosity,
          theme: state.theme,
          freshSessions: state.freshSessions,
          abnormalExitsLastChecked: state.abnormalExitsLastChecked,
          dismissedUserLimitToast: state.dismissedUserLimitToast
        }
      },
      storage: createJSONStorage(() => localStorage, {
        reviver: (key, value) => {
          // always check for notification permission when loading from localstorage
          switch (key) {
            case "sessionNotify": {
              // Notification can be undefined in insecure contexts
              // If there is no Notification API, this setting must be loaded as false
              if (typeof Notification === "undefined") {
                return false
              }
              // If the permission has been denied or reset to default, this setting must be loaded as false
              if (Notification.permission === "denied" || Notification.permission === "default") {
                return false
              }
              // the remaining case is permission granted, in which case we fallthrough and return
              break
            }
            case "freshSessions":
              return new Set(value as string[])
          }
          return value
        },
        replacer: (key, value) => {
          // in an insecure context, always store as false on any change
          switch (key) {
            case "sessionNotify": {
              if (typeof Notification === "undefined") {
                return false
              }
              // If the permission has been denied or reset to default, this setting must be stored as false
              if (Notification.permission === "denied" || Notification.permission === "default") {
                return false
              }
              break
            }
            case "freshSessions":
              return Array.from(value as Set<string>)
          }
          return value
        }
      })
    }
  )
)
