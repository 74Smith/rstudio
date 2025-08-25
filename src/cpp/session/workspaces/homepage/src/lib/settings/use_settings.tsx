import { useContext } from "react"
import { SettingsContext } from "./settings_context"

export function useSettings() {
  const context = useContext(SettingsContext)

  // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
  if (context === undefined) throw new Error("useSettings must be used within a SettingsProvider")

  return context
}
