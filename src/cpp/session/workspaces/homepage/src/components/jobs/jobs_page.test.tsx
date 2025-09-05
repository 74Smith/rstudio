import { createRootRoute, createRouter, RouterProvider } from "@tanstack/react-router"
import { delay, http, HttpResponse } from "msw"
import { describe, it, expect } from "vitest"
import { JobsPage } from "./jobs_page"
import { SERVER } from "@/lib/api"
import { MOCK_API_MODEL } from "@/test/handlers"
import { MOCK_API_JOBS } from "@/test/mocks"
import { server } from "@/test/server"
import { render } from "@/test/utils"

describe("JobsPage component", () => {
  it("smoke test: loading", () => {
    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    server.use(http.post(SERVER("get_completed_audited_jobs"), () => delay("infinite")))
    render(<JobsPage />)
  })

  it("smoke test: no jobs", () => {
    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    server.use(http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({ jobs: [] })))
    render(<JobsPage />)
  })

  it("smoke test: some jobs", () => {
    const jobs = MOCK_API_JOBS
    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    server.use(http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({ jobs })))
    render(<JobsPage />)
  })

  it("smoke test: error", async () => {
    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    server.use(http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.error()))
    const { findByText } = render(<JobsPage />)
    // We will be shown an error message
    await findByText("There was an error loading the jobs.")
  })

  it("smoke test: audited jobs are disabled", async () => {
    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    // When audited jobs are disabled, the API returns a 404
    server.use(http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({}, { status: 404 })))
    const { findByText } = render(<JobsPage />)
    // We will NOT be shown an error message
    await expect(findByText("There was an error loading the jobs.")).rejects.toThrow()
  })

  it.each([
    { length: 10, visible: false },
    { length: 25, visible: false },
    { length: 50, visible: false },
    { length: 75, visible: false },
    { length: 100, visible: true }, // JobsPage will paginate when the API returns 100 or more jobs
    { length: 125, visible: true }
  ])("pagination when the API returns $length jobs", async ({ length, visible }) => {
    const jobs = new Array(length)
    jobs.fill(MOCK_API_JOBS[0])

    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    server.use(
      http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({ audited_jobs: jobs, result: true }))
    )

    const root = createRootRoute()
    const router = createRouter({
      routeTree: root,
      defaultComponent: JobsPage
    })
    const { findByText } = render(<RouterProvider router={router} />)

    const loadMore = await findByText("Load More")
    if (visible) {
      expect(loadMore).not.toHaveClass("hidden")
    } else {
      expect(loadMore).toHaveClass("hidden")
    }
  })
})
