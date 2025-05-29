import "./app.css"

// Import the generated route tree
import { createRouteMask, createRouter, Navigate, RouterProvider } from "@tanstack/react-router"
import { routeTree } from "./routeTree.gen"
import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { ApiClientProvider } from "./lib/api/api_client_provider"
import { CredentialsProvider } from "./credentials/credentials_provider"
import { LauncherProvider } from "./launcher/launcher_provider"
import { SettingsProvider } from "./lib/settings/settings_provider"

// Create a new router instance
const queryClient = new QueryClient()
const router = createRouter({
  routeTree,
  defaultNotFoundComponent: () => {
    return <Navigate to="/" />
  },
  context: {
    queryClient
  },
  routeMasks: [
    createRouteMask({
      routeTree,
      from: "/jobs",
      to: "/"
    }),
    createRouteMask({
      routeTree,
      from: "/settings",
      to: "/"
    }),
    createRouteMask({
      routeTree,
      from: "/settings/credentials",
      to: "/"
    })
  ]
})

// Register the router instance for type safety
declare module "@tanstack/react-router" {
  interface Register {
    router: typeof router
  }
}

// TODO: LauncherClient needs its constructor to be modified, and needs some extra functions to set some
// properties after the model loads

function App() {
  return (
    <SettingsProvider>
      <QueryClientProvider client={queryClient}>
        <ApiClientProvider>
          <CredentialsProvider>
            <LauncherProvider>
              <RouterProvider router={router} />
            </LauncherProvider>
          </CredentialsProvider>
        </ApiClientProvider>
      </QueryClientProvider>
    </SettingsProvider>
  )
}

export default App
