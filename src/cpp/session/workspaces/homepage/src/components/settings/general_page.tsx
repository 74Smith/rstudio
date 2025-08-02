import { BellIcon, LockIcon, MoonIcon, UserIcon } from "lucide-react"
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from "../ui/card"
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from "../ui/select"
import { Button } from "../ui/button"
import { SignOutButton } from "./sign_out_button"
import { AutoJoin, SessionNotify } from "@/components/settings/session_settings"
import { Separator } from "@/components/ui/separator"
import { useModel } from "@/lib/api/queries"
import { useSettings } from "@/lib/settings/settings_provider"
import type { SettingsState, Theme } from "@/lib/settings/settings_store"
import { getUsername } from "@/lib/utils/model"

export function GeneralPage() {
  const { theme, setTheme, disableNotifications, statusUpdateVerbosity, setStatusUpdateVerbosity } = useSettings()
  const { data: model } = useModel()

  return (
    <>
      <div className="mb-8 flex justify-between">
        <div>
          <h1 className="text-3xl font-bold">Settings </h1>
          <p className="text-muted-foreground">Manage your account settings and preferences.</p>
        </div>
      </div>
      <div className="space-y-6">
        <Card>
          <CardHeader>
            <div className="flex items-center gap-2">
              <UserIcon className="h-5 w-5" />
              <CardTitle>Account Info</CardTitle>
            </div>
            <CardDescription>Information about your account.</CardDescription>
          </CardHeader>
          <CardContent className="space-y-4">
            <div className="flex items-center justify-between">
              <div>
                <p className="font-medium">Username</p>
                <p className="text-sm text-muted-foreground">{getUsername(model)}</p>
              </div>
              <SignOutButton />
            </div>
          </CardContent>
        </Card>

        <Card>
          <CardHeader>
            <div className="flex items-center gap-2">
              <MoonIcon className="h-5 w-5" />
              <CardTitle>Appearance</CardTitle>
            </div>
            <CardDescription>Customize how the application looks.</CardDescription>
          </CardHeader>
          <CardContent className="space-y-4">
            <div className="flex items-center justify-between">
              <div>
                <p className="font-medium">Theme</p>
                <p className="text-sm text-muted-foreground">Select your preferred theme.</p>
              </div>

              <Select value={theme} onValueChange={(value: Theme) => setTheme(value)}>
                <SelectTrigger aria-label="Theme selection" className="w-64">
                  <SelectValue placeholder="Select Theme" />
                </SelectTrigger>
                <SelectContent>
                  <SelectItem value="system">System</SelectItem>
                  <SelectItem value="light">Light</SelectItem>
                  <SelectItem value="dark">Dark</SelectItem>
                  <SelectItem value="high-c">High Contrast</SelectItem>
                </SelectContent>
              </Select>
            </div>

            <Separator />

            <div className="flex items-center justify-between">
              <div>
                <p className="font-medium">Default Homepage</p>
                <p className="text-sm text-muted-foreground">Use the legacy homepage by default</p>
              </div>
              <Button
                variant="secondary"
                className="bg-input/30"
                onClick={() => {
                  window.localStorage.setItem("use-legacy-homepage", "true")
                  window.location.reload()
                }}
              >
                Switch to Legacy Homepage
              </Button>
            </div>
          </CardContent>
        </Card>

        <Card>
          <CardHeader>
            <div className="flex items-center gap-2">
              <BellIcon className="h-5 w-5" />
              <CardTitle>Sessions</CardTitle>
            </div>
            <CardDescription>Configure how you receive session notifications.</CardDescription>
          </CardHeader>
          <CardContent className="space-y-4">
            <div className="flex items-center justify-between">
              <div>
                <p className="font-medium">Auto-join Sessions</p>
                <p className="text-sm text-muted-foreground">Automatically join sessions when they are ready</p>
              </div>
              <AutoJoin />
            </div>
            <Separator />
            <div className="flex items-center justify-between">
              <div>
                <p className="font-medium">Notify when Sessions are ready</p>
                <p className="text-sm text-muted-foreground">
                  Send notification when ready
                  {disableNotifications && (
                    <>
                      {". "}
                      <span className="text-sm font-semibold">
                        *Browser has disabled notifications <LockIcon className="inline h-3 w-3" />
                      </span>{" "}
                    </>
                  )}
                </p>
              </div>
              <SessionNotify />
            </div>
            <Separator />
            <div className="flex items-center justify-between">
              <div>
                <p className="font-medium">Status update verbosity</p>
                <p className="text-sm text-muted-foreground">
                  Enable or disable live updates in screen readers for session statuses
                </p>
              </div>
              <Select
                value={statusUpdateVerbosity}
                onValueChange={(value) => setStatusUpdateVerbosity(value as SettingsState["statusUpdateVerbosity"])}
              >
                <SelectTrigger aria-label="Status update verbosity" className="w-64">
                  <SelectValue />
                </SelectTrigger>
                <SelectContent>
                  <SelectItem value="off">Off</SelectItem>
                  <SelectItem value="polite">Polite</SelectItem>
                </SelectContent>
              </Select>
            </div>
          </CardContent>
        </Card>
      </div>
    </>
  )
}
