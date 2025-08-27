import { Outlet, createRootRoute } from "@tanstack/react-router"
import * as React from "react"
import { Toaster } from "sonner"
import { ThemeProvider } from "@/components/theme_provider.tsx"

export const Route = createRootRoute({
  component: RootComponent
})

function RootComponent() {
  return (
    <React.Fragment>
      <ThemeProvider defaultTheme="light" storageKey="vite-ui-theme">
        <Toaster position="top-center" />
        <Outlet />
      </ThemeProvider>
    </React.Fragment>
  )
}
