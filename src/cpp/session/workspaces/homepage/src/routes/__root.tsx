import { useEffect } from "react"
import type { QueryClient } from "@tanstack/react-query"
import { Outlet, createRootRouteWithContext, useNavigate } from "@tanstack/react-router"
import * as React from "react"
import { Toaster } from "sonner"
import z from "zod"
import { getModelOptions } from "@/lib/api/queries"
import { ApiClient } from "@/lib/api"
import { Footer, Header } from "@/components/layout"

interface RouterContext {
  queryClient: QueryClient
}

const rootSearchSchema = z.object({
  job: z.string().optional(),
  auditedJob: z.string().optional()
})

export const Route = createRootRouteWithContext<RouterContext>()({
  component: RootComponent,
  // Load the model in the root route to guarantee at least one load
  loader: async ({ context }) => {
    const queryClient = context.queryClient
    const apiClient = new ApiClient()
    const modelOptions = getModelOptions(apiClient)
    return await queryClient.ensureQueryData(modelOptions)
  },
  validateSearch: rootSearchSchema
})

function RootComponent() {
  const { job: jobId, auditedJob: auditedJobId } = Route.useSearch()
  const navigate = useNavigate()

  const data = Route.useLoaderData()

  const footerOptions = {
    debugBuild: data.debug_build,
    copyrightYear: data.copyright_year,
    commit: data.commit,
    version: data.version,
    releaseName: data.release_name,
    userLimitStatus: data.user_limit_status
  }

  useEffect(() => {
    const idValue = jobId ?? auditedJobId
    if (idValue) {
      navigate({ to: "/jobs/$jobId", params: { jobId: idValue } })
    }
  }, [jobId, auditedJobId, navigate])

  return (
    <React.Fragment>
      <div className="flex min-h-screen flex-col">
        <Toaster />
        <Header />
        <div className="flex-1 px-8">
          <Outlet />
        </div>
        <Footer {...footerOptions} />
      </div>
    </React.Fragment>
  )
}
