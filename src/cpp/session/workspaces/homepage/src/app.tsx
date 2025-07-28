import "./app.css"

// Import the generated route tree
import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { createRouteMask, createRouter, Navigate, RouterProvider } from "@tanstack/react-router"
import { CodeOssDbManager } from "./components/code_oss_db"
import { Monitor } from "./components/monitor"
import { ExpirationMonitor } from "./components/monitors/expiration_monitor"
import { PollingMonitor } from "./components/monitors/polling_monitor"
import { createProjectsTableStore } from "./components/projects/projects_table_store"
import { ProjectsTableStoreContext } from "./components/projects/projects_table_store_provider"
import { CredentialsProvider } from "./credentials/credentials_provider"
import { LauncherProvider } from "./launcher/launcher_provider"
import { createLauncherStore } from "./launcher/launcher_store"
import { LauncherStoreContext } from "./launcher/launcher_store_provider"
import { ApiClientProvider } from "./lib/api/api_client_provider"
import { ExpirationMonitorContext } from "./lib/api/expiration_provider"
import { createExpirationStore } from "./lib/api/expiration_store"
import { SettingsProvider } from "./lib/settings/settings_provider"
import { routeTree } from "./routeTree.gen"
import { StreamingJobStatusMonitor } from "./components/monitors/streaming_job_status_monitor"
import { ROOT } from "@/lib/api/api_client"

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
      from: "/projects",
      to: "/"
    }),
    createRouteMask({
      routeTree,
      from: "/projects/jobs/$jobId",
      to: "/"
    }),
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
const expirationStore = createExpirationStore()

function App() {
  return (
    <SettingsProvider>
      <QueryClientProvider client={queryClient}>
        <ApiClientProvider>
          <ExpirationMonitorContext.Provider value={expirationStore}>
            <CredentialsProvider>
              <LauncherProvider>
                <LauncherStoreContext.Provider value={launcherStore}>
                  <Monitor />
                  <PollingMonitor />
                  <ExpirationMonitor />
                  <CodeOssDbManager />
                  <StreamingJobStatusMonitor />
                  <ProjectsTableStoreContext.Provider value={projectsTableStore}>
                    <RouterProvider router={router} />
                  </ProjectsTableStoreContext.Provider>
                </LauncherStoreContext.Provider>
              </LauncherProvider>
            </CredentialsProvider>
          </ExpirationMonitorContext.Provider>
        </ApiClientProvider>
      </QueryClientProvider>
    </SettingsProvider>
  )
}

export default App
