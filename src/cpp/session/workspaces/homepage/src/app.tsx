import "./app.css"

// Import the generated route tree
import { ROOT } from "@/lib/api/api_client"
import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { createRouteMask, createRouter, Navigate, RouterProvider } from "@tanstack/react-router"
import { createProjectsTableStore } from "./components/projects/projects_table_store"
import { ProjectsTableStoreContext } from "./components/projects/projects_table_store_provider"
import { CredentialsProvider } from "./credentials/credentials_provider"
import { LauncherProvider } from "./launcher/launcher_provider"
import { ApiClientProvider } from "./lib/api/api_client_provider"
import { SettingsProvider } from "./lib/settings/settings_provider"
import { LauncherStoreContext } from "./launcher/launcher_store_provider"
import { createLauncherStore } from "./launcher/launcher_store"
import { routeTree } from "./routeTree.gen"
import { Monitor } from "./components/monitor"

// Create a new router instance
const queryClient = new QueryClient()
const router = createRouter({
  routeTree,
  basepath: new URL(ROOT).pathname,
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
      from: "/jobs/$jobId",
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

const launcherStore = createLauncherStore()
const projectsTableStore = createProjectsTableStore()

function App() {
  return (
    <SettingsProvider>
      <QueryClientProvider client={queryClient}>
        <ApiClientProvider>
          <Monitor />
          <CredentialsProvider>
            <LauncherProvider>
              <LauncherStoreContext.Provider value={launcherStore}>
                <ProjectsTableStoreContext.Provider value={projectsTableStore}>
                  <RouterProvider router={router} />
                </ProjectsTableStoreContext.Provider>
              </LauncherStoreContext.Provider>
            </LauncherProvider>
          </CredentialsProvider>
        </ApiClientProvider>
      </QueryClientProvider>
    </SettingsProvider>
  )
}

export default App
