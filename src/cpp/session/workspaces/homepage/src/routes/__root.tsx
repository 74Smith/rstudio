import { Footer, Header } from "@/components/layout"
import { ApiClient } from "@/lib/api"
import { getModelOptions } from "@/lib/api/queries"
import type { QueryClient } from "@tanstack/react-query"
import { Outlet, createRootRouteWithContext } from "@tanstack/react-router"
import * as React from "react"
import { Toaster } from "sonner"

interface RouterContext {
  queryClient: QueryClient
}

export const Route = createRootRouteWithContext<RouterContext>()({
  component: RootComponent,
  // Load the model in the root route to guarantee at least one load
  loader: async ({ context }) => {
    const queryClient = context.queryClient
    const apiClient = new ApiClient()
    const modelOptions = getModelOptions(apiClient)
    return await queryClient.ensureQueryData(modelOptions)
  }
})

function RootComponent() {
  const data = Route.useLoaderData()

  const footerOptions = {
    debugBuild: data.debug_build,
    copyrightYear: data.copyright_year,
    commit: data.commit,
    version: data.version,
    releaseName: data.release_name
  }

  return (
    <React.Fragment>
      <div className="flex min-h-screen flex-col">
        <Header />
        <div className="flex-1 px-8">
          <Outlet />
        </div>
        <Footer {...footerOptions} />
        <Toaster />
      </div>
    </React.Fragment>
  )
}
