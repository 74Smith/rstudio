import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import React from "react"
import { createProjectsTableStore } from "@/components/projects/projects_table_store"
import { ProjectsTableStoreContext } from "@/components/projects/projects_table_store_provider"
import { LauncherProvider } from "@/launcher/launcher_provider"
import { createLauncherStore } from "@/launcher/launcher_store"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"
import { ApiClient, ApiClientProvider, ROOT } from "@/lib/api/api_client"
import { ExpirationMonitorContext } from "@/lib/api/expiration_provider"
import { createExpirationStore } from "@/lib/api/expiration_store"
import { env } from "@/env"
import { clearDatabasesWithPrefix } from "@/lib/api/code_oss_db"
import { CLEAR_POSITRON_DB_ON_LOGOUT, CLEAR_VSCODE_DB_ON_LOGOUT } from "@/lib/constants"

export function TestWrapper({ children }: { children: React.ReactNode }) {
  const queryClient = new QueryClient({ defaultOptions: { queries: { retry: false } } })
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

  return (
    <QueryClientProvider client={queryClient}>
      <ApiClientProvider value={apiClient}>
        <ExpirationMonitorContext.Provider value={expirationStore}>
          <LauncherProvider>
            <LauncherStoreContext.Provider value={launcherStore}>
              <ProjectsTableStoreContext.Provider value={projectsTableStore}>
                {children}
              </ProjectsTableStoreContext.Provider>
            </LauncherStoreContext.Provider>
          </LauncherProvider>
        </ExpirationMonitorContext.Provider>
      </ApiClientProvider>
    </QueryClientProvider>
  )
}
