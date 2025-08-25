import { useEffect, useState, type JSX, type PropsWithChildren } from "react"
import { SettingsContext, type SettingsContextProps } from "./settings_context"
import { useSettingsStore } from "@/lib/settings"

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
