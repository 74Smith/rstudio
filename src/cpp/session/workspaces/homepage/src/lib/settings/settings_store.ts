import { create } from "zustand"
import { createJSONStorage, persist } from "zustand/middleware"

export type Theme = "dark" | "light" | "system" | "posit" | "high_contrast"

export interface SettingsState {
  autoJoin: boolean
  sessionNotify: boolean
  theme: Theme

  setAutoJoin: (autoJoin: boolean) => void
  setTheme: (theme: Theme) => void
  setSessionNotify: (sessionNotify: boolean) => void
}

/**
 * Zustand store for managing the theme.
 */
export const useSettingsStore = create<SettingsState>()(
  persist(
    (set) => ({
      theme: "system",
      autoJoin: true,
      sessionNotify: false,
      setAutoJoin: (autoJoin) => {
        set((_state) => ({ autoJoin }))
      },
      setTheme: (theme) => {
        set((_state) => ({ theme }))
      },
      setSessionNotify: (sessionNotify) => {
        set((_state) => ({ sessionNotify }))
      }
    }),
    {
      name: "settings-storage",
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
