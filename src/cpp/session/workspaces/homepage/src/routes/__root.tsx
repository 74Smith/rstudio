import { useEffect } from "react"
import type { QueryClient } from "@tanstack/react-query"
import { Outlet, createRootRouteWithContext, useNavigate } from "@tanstack/react-router"
import * as React from "react"
import { Toaster } from "sonner"
import z from "zod"
import { getModelOptions } from "@/lib/api/queries"
import { ApiClient } from "@/lib/api"
import { Footer, Header } from "@/components/layout"
import { StateNoLauncher } from "@/components/state_no_launcher"
import { usePollingStore } from "@/lib/api/polling_store"

interface RouterContext {
  queryClient: QueryClient
}

const rootSearchSchema = z.object({
  job: z.string().optional(),
  auditedJob: z.string().optional(),
  resumeSession: z.coerce.string().optional(),
  projectId: z.coerce.string().optional()
})

export const Route = createRootRouteWithContext<RouterContext>()({
  component: RootComponent,
  // Load the model in the root route to guarantee at least one load
  loader: async ({ context }) => {
    const queryClient = context.queryClient
    const apiClient = new ApiClient()
    const modelOptions = getModelOptions(apiClient)
    // We use a different querykey to ensure it doesn't pickup an active query, e.g. from a Monitor
    // that may have loaded before the router. We want to ensure we do not retry so we can quickly
    // fail and show an error to the user.
    return queryClient.ensureQueryData({ ...modelOptions, queryKey: ["router-sanity-check"], retry: 0 })
  },
  validateSearch: rootSearchSchema
})

function RootComponent() {
  const { job: jobId, auditedJob: auditedJobId } = Route.useSearch()
  const navigate = useNavigate()

  const data = Route.useLoaderData()

  const jobsError = usePollingStore((store) => store.jobsError)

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
        {jobsError && <StateNoLauncher error={jobsError} />}
        <div className="flex-1 px-8">
          <Outlet />
        </div>
        <Footer {...footerOptions} />
      </div>
    </React.Fragment>
  )
}
