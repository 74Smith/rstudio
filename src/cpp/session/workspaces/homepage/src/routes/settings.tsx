import { createFileRoute, Outlet } from "@tanstack/react-router"
import { SettingsSidebar } from "@/components/settings/settings_sidebar"

export const Route = createFileRoute("/settings")({
  component: RouteComponent
})

function RouteComponent() {
  return (
    <div>
      <div>
        <h1 className="text-2xl font-bold">Settings</h1>
        <hr className="mt-4" />
      </div>
      <div className="mt-8 flex gap-8">
        <SettingsSidebar />
        <div className="mr-8 flex-1">
          <Outlet />
        </div>
      </div>
    </div>
  )
}
