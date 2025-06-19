import { create } from "zustand"
import { createJSONStorage, persist } from "zustand/middleware"

export type Theme = "dark" | "light" | "system" | "posit" | "high_contrast"

export interface SettingsState {
  autoJoin: boolean
  sessionNotify: boolean
  theme: Theme

  notifyForSessions: Set<string>
}

export interface SettingsActions {
  setAutoJoin: (autoJoin: boolean) => void
  setTheme: (theme: Theme) => void
  setSessionNotify: (sessionNotify: boolean) => void

  setNotifyForSessions: (ids: string[]) => void
  clearNotifyForSessions: (ids: string[]) => void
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
      notifyForSessions: new Set<string>(),
      setAutoJoin: (autoJoin) => {
        set((_state) => ({ autoJoin }))
      },
      setTheme: (theme) => {
        set((_state) => ({ theme }))
      },
      setSessionNotify: (sessionNotify) => {
        set((_state) => ({ sessionNotify }))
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
        })
    }),
    {
      name: "settings-storage",
      partialize: (state) => {
        // only persist the settings that are not derived from the Notification API
        return {
          autoJoin: state.autoJoin,
          sessionNotify: state.sessionNotify,
          theme: state.theme
        }
      },
      storage: createJSONStorage(() => localStorage, {
        reviver: (key, value) => {
          // always check for notification permission when loading from localstorage
          if (key === "sessionNotify") {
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
          }
          return value
        },
        replacer: (key, value) => {
          // in an insecure context, always store as false on any change
          if (key === "sessionNotify") {
            if (typeof Notification === "undefined") {
              return false
            }
            // If the permission has been denied or reset to default, this setting must be stored as false
            if (Notification.permission === "denied" || Notification.permission === "default") {
              return false
            }
          }
          return value
        }
      })
    }
  )
)
