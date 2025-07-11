import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { render, renderHook, type RenderHookOptions, type RenderOptions } from "@testing-library/react"
import React, { type ReactElement } from "react"
import { createProjectsTableStore } from "@/components/projects/projects_table_store"
import { ProjectsTableStoreContext } from "@/components/projects/projects_table_store_provider"
import { LauncherProvider } from "@/launcher/launcher_provider"
import { createLauncherStore } from "@/launcher/launcher_store"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"
import { ApiClientProvider } from "@/lib/api/api_client_provider"
import { createExpirationStore } from "@/lib/api/expiration_store"
import { ExpirationMonitorContext } from "@/lib/api/expiration_provider"

const AllTheProviders = ({ children }: { children: React.ReactNode }) => {
  const queryClient = new QueryClient({ defaultOptions: { queries: { retry: false } } })
  const launcherStore = createLauncherStore()
  const projectsTableStore = createProjectsTableStore()
  const expirationStore = createExpirationStore()
  return (
    <QueryClientProvider client={queryClient}>
      <ApiClientProvider>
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

const customRender = (ui: ReactElement, options?: Omit<RenderOptions, "wrapper">) =>
  render(ui, { wrapper: AllTheProviders, ...options })

export function customRenderHook<T>(render: () => T, options?: Omit<RenderHookOptions<T>, "wrapper">) {
  return renderHook(render, { wrapper: AllTheProviders, ...options })
}

export * from "@testing-library/react"
export { customRender as render, customRenderHook as renderHook }
