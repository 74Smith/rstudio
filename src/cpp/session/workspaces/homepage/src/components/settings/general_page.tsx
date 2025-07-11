import { BellIcon, LockIcon, MoonIcon, UserIcon } from "lucide-react"
import { createRef } from "react"
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from "../ui/card"
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from "../ui/select"
import { AutoJoin, SessionNotify } from "@/components/settings/session_settings"
import { Button } from "@/components/ui/button"
import { Separator } from "@/components/ui/separator"
import { env } from "@/env"
import { useSettings } from "@/lib/settings/settings_provider"
import type { Theme } from "@/lib/settings/settings_store"
import { SERVER } from "@/lib/api"
import { useModel } from "@/lib/api/queries"
import { getUsername } from "@/lib/utils/model"
import { useClearCodeOssDbs } from "@/lib/api/mutations"

export function GeneralPage() {
  const clearCodeOssDbs = useClearCodeOssDbs()

  const { theme, setTheme, disableNotifications } = useSettings()
  const { data: model } = useModel()

  const formRef = createRef<HTMLFormElement>()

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
            <div className="flex cursor-pointer items-center justify-between">
              <div>
                <p className="font-medium">Username</p>
                <p className="text-sm text-muted-foreground">{getUsername(model)}</p>
              </div>
              <form
                ref={formRef}
                action={SERVER("auth-sign-out")}
                method="POST"
                className="justiy-center flex"
                onSubmit={(e) => {
                  e.preventDefault()
                  const target = formRef.current
                  clearCodeOssDbs().then(() => {
                    target?.submit()
                  })
                }}
              >
                <input
                  type="hidden"
                  name="rs-csrf-token"
                  value={window.workbench?.csrfToken ?? env.PUBLIC_CSRF_TOKEN}
                />
                <Button type="submit">Sign Out</Button>
              </form>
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
            <div className="flex cursor-pointer items-center justify-between">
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
                  <SelectItem value="posit">Posit</SelectItem>
                  <SelectItem value="high_contrast">High Contrast</SelectItem>
                </SelectContent>
              </Select>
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
          </CardContent>
        </Card>
      </div>
    </>
  )
}
