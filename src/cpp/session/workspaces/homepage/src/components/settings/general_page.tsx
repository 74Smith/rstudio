import { SettingsHeader } from "@/components/settings/settings_header"
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from "@/components/ui/select"
import { AutoJoin, SessionNotify } from "@/components/settings/session_settings"
import { useSettings } from "@/lib/settings/settings_provider"
import type { Theme } from "@/lib/settings/settings_store"

export function GeneralPage() {
  const { theme, setTheme, disableNotifications } = useSettings()

  return (
    <div>
      <SettingsHeader>General Settings</SettingsHeader>
      <h3 className="text-xl font-bold">Theme</h3>
      <Select value={theme} onValueChange={(value: Theme) => setTheme(value)}>
        <SelectTrigger aria-label="Theme selection" className="w-64">
          <SelectValue placeholder="Select Theme" />
        </SelectTrigger>
        <SelectContent>
          <SelectItem value="system">System</SelectItem>
          <SelectItem value="light">Light</SelectItem>
          <SelectItem value="dark">Dark</SelectItem>
          <SelectItem value="posit">Posit</SelectItem>
          <SelectItem value="high_contrast">High Contrast</SelectItem>
        </SelectContent>
      </Select>
      <div className="h-4" />
      <h3 className="text-xl font-bold">Session</h3>
      <div className="flex gap-2">
        <AutoJoin />
        <div className="flex flex-col items-center justify-center gap-1">
          <SessionNotify />
          {disableNotifications && <div className="text-sm opacity-50">Browser has disabled notifications</div>}
        </div>
      </div>
    </div>
  )
}
