import { createContext, useContext, useEffect, useState, type JSX, type PropsWithChildren } from "react"
import { useSettingsStore, type SettingsStore } from "@/lib/settings/settings_store"

export interface SettingsContextProps extends SettingsStore {
  disableNotifications: boolean
}

// disableNotifications is a calculated state and should not be considered part of the SettingsState
// but we do want it to be passed into the context so that components can access it
const SettingsContext = createContext<SettingsContextProps>({
  autoJoin: false,
  sessionNotify: false,
  theme: "system",
  notifyForSessions: new Set<string>(),
  freshSessions: new Set<string>(),
  abnormalExitsLastChecked: Date.now(),
  dismissedUserLimitToast: 0,
  disableNotifications: false,
  statusUpdateVerbosity: "off",
  setAutoJoin: () => null,
  setTheme: () => null,
  setSessionNotify: () => null,
  setNotifyForSessions: () => null,
  clearNotifyForSessions: () => null,
  markSessionFresh: () => null,
  markSessionUsed: () => null,
  setAbnormalExitsLastChecked: () => null,
  setDismissedUserLimitToast: () => void 0,
  setStatusUpdateVerbosity: () => null
})

export const SettingsProvider = ({
  children,
  value
}: PropsWithChildren & { value?: Partial<SettingsContextProps> }): JSX.Element => {
  const settingsStore = useSettingsStore((state) => state)
  const { theme } = settingsStore

  const [disableNotifications, setDisableNotifications] = useState(
    typeof Notification === "undefined" || Notification.permission === "denied"
  )

  // effect to watch for changes in notification permission
  useEffect(() => {
    const onChange = () => {
      if (typeof Notification === "undefined") {
        setDisableNotifications(true)
        return
      }

      const permission = Notification.permission

      switch (permission) {
        case "default":
          setDisableNotifications(false)
          settingsStore.setSessionNotify(false)
          break
        case "denied":
          setDisableNotifications(true)
          settingsStore.setSessionNotify(false)
          break
      }
    }

    let status: PermissionStatus | undefined

    async function watchPermissionEvent() {
      try {
        status = await navigator.permissions.query({ name: "notifications" })
        status.addEventListener("change", onChange)
      } catch (_err) {
        // do nothing
      }
    }
    watchPermissionEvent()

    return () => {
      status?.removeEventListener("change", onChange)
    }
  }, [settingsStore])

  useEffect(() => {
    const root = window.document.documentElement

    root.classList.remove("light", "dark", "high-c")

    if (theme === "system") {
      const systemTheme = window.matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light"

      root.classList.add(systemTheme)
      return
    }

    root.classList.add(theme)
  }, [theme])

  return (
    <SettingsContext.Provider value={{ ...settingsStore, disableNotifications, ...value }}>
      {children}
    </SettingsContext.Provider>
  )
}

export function useSettings() {
  const context = useContext(SettingsContext)

  // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
  if (context === undefined) throw new Error("useSettings must be used within a SettingsProvider")

  return context
}
