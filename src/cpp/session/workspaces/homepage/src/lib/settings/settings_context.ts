import { createContext } from "react"
import type { SettingsStore } from "./settings_store"

export interface SettingsContextProps extends SettingsStore {
  disableNotifications: boolean
}

// disableNotifications is a calculated state and should not be considered part of the SettingsState
// but we do want it to be passed into the context so that components can access it
export const SettingsContext = createContext<SettingsContextProps>({
  autoJoin: false,
  sessionNotify: false,
  theme: "system",
  notifyForSessions: new Set<string>(),
  freshSessions: new Set<string>(),
  abnormalExitsLastChecked: Date.now(),
  dismissedUserLimitToast: 0,
  disableNotifications: false,
  statusUpdateVerbosity: "off",
  launcherShowAdvanced: false,
  setAutoJoin: () => null,
  setTheme: () => null,
  setSessionNotify: () => null,
  setNotifyForSessions: () => null,
  clearNotifyForSessions: () => null,
  markSessionFresh: () => null,
  markSessionUsed: () => null,
  setAbnormalExitsLastChecked: () => null,
  setDismissedUserLimitToast: () => void 0,
  setStatusUpdateVerbosity: () => null,
  setLauncherShowAdvanced: () => null
})
