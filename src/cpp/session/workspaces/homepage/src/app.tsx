import "./app.css"

// Import the generated route tree
import { ErrorBoundary } from "react-error-boundary"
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
import { ApiClient, ApiClientProvider, ROOT } from "./lib/api/api_client"
import { ExpirationMonitorContext } from "./lib/api/expiration_provider"
import { createExpirationStore } from "./lib/api/expiration_store"
import { SettingsProvider } from "./lib/settings"
import { routeTree } from "./routeTree.gen"
import { StreamingJobStatusMonitor } from "./components/monitors/streaming_job_status_monitor"
import { CLEAR_POSITRON_DB_ON_LOGOUT, CLEAR_VSCODE_DB_ON_LOGOUT } from "./lib/constants"
import { env } from "./env"
import { clearDatabasesWithPrefix } from "./lib/api/code_oss_db"
import { log, Log } from "./lib/logging"
import { PositIcon } from "./components/icons/posit_icon"
import { PositTitle } from "./components/icons/posit_title"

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

// put this in the react side so it doesn't mess with unit tests and non-DOM ts contexts
declare global {
  interface Window {
    workbenchLog: Log
  }
}

window.workbenchLog = log
log.level = sessionStorage.getItem("workbench-log-level") ?? "log"
log.store = (level) => {
  sessionStorage.setItem("workbench-log-level", level)
}

const launcherStore = createLauncherStore()
const projectsTableStore = createProjectsTableStore()
const expirationStore = createExpirationStore()

const apiClient = new ApiClient({
  csrfToken: window.workbench?.csrfToken ?? env.PUBLIC_CSRF_TOKEN,
  onUnauthorized: async () => {
    // nice to have
    // the login screen also does this check and operation
    // both storage items are always set to either "true" or "false" when the homepage loads
    // so they will never be null
    if (localStorage.getItem(CLEAR_VSCODE_DB_ON_LOGOUT) === "true") {
      await clearDatabasesWithPrefix("vscode-web")
    }
    if (localStorage.getItem(CLEAR_POSITRON_DB_ON_LOGOUT) === "true") {
      await clearDatabasesWithPrefix("positron-web")
    }

    // Build the redirect path
    const path = env.PUBLIC_AUTH_SIGN_IN_PATH
    const logout = new URL(path, ROOT)
    logout.searchParams.set("appUri", window.location.pathname)
    window.location.assign(logout)
  }
})

function AppError({ error }: { error: Error }) {
  return (
    <>
      <div className="flex items-start justify-items-center overflow-hidden px-8 py-4">
        <PositIcon className="size-8" />
        <PositTitle className="h-8 max-w-[30vw] fill-current opacity-0 transition-opacity sm:opacity-100" />
      </div>
      <div className="px-8 py-4" data-app-error={error.message}>
        <h1 className="mb-4 font-bold">Something went wrong</h1>
        <pre className="text-sm break-all whitespace-pre-wrap">{error.message}</pre>
        <br />
        {!!error.stack && <pre className="text-sm break-all whitespace-pre-wrap">{error.stack}</pre>}
      </div>
    </>
  )
}

function App() {
  try {
    return (
      <ErrorBoundary fallbackRender={AppError}>
        <SettingsProvider>
          <QueryClientProvider client={queryClient}>
            <ApiClientProvider value={apiClient}>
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
      </ErrorBoundary>
    )
  } catch (error) {
    return <AppError error={error as Error} />
  }
}

export default App
