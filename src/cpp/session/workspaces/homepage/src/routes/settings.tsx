import { Button } from "@/components/ui/button"
import { useTheme } from "@/lib/theme/theme_provider"
import { createFileRoute } from "@tanstack/react-router"

export const Route = createFileRoute("/settings")({
  component: RouteComponent
})

function RouteComponent() {
  const { setTheme, theme } = useTheme()

  return (
    <>
      <div>Hello "/settings"!</div>
      <div>
        <Button
          onClick={() => {
            setTheme(theme === "light" ? "dark" : "light")
          }}
        >
          Switch to {theme === "light" ? "Dark" : "Light"} Theme
        </Button>
      </div>
    </>
  )
}
