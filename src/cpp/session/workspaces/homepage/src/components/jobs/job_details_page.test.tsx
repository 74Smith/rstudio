import userEvent from "@testing-library/user-event"
import { delay, http, HttpResponse } from "msw"
import { describe, expect, it } from "vitest"
import { JobDetailsPage } from "./job_details_page"
import { LAUNCHER, SERVER } from "@/lib/api"
import { MOCK_API_MODEL } from "@/test/handlers"
import { MOCK_API_JOBS, MOCK_AUDITED_JOB, MOCK_AUDITED_JOB_DETAILS } from "@/test/mocks"
import { server } from "@/test/server"
import { render } from "@/test/utils"

describe("JobDetailsPage component", () => {
  it("smoke test", async () => {
    const model = MOCK_API_MODEL
    const job = MOCK_API_MODEL.jobs[0]
    server.use(http.get("/api/model", () => HttpResponse.json(model)))
    server.use(
      http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({ audited_jobs: [], result: true }))
    )
    server.use(http.post(LAUNCHER("get_job"), () => HttpResponse.json({ job })))
    server.use(http.post(LAUNCHER("output_stream"), () => delay("infinite")))
    const { findByText } = render(<JobDetailsPage jobId={job.id} />)

    // We should see some of the job details
    await findByText(job.name)
  })

  it("smoke test w/ running job", async () => {
    const job = MOCK_API_JOBS[0]
    const model = { ...MOCK_API_MODEL, jobs: [job] }
    expect(job.status).toBe("Running") // this is a running job test after all
    server.use(http.get("/api/model", () => HttpResponse.json(model)))
    server.use(
      http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({ audited_jobs: [], result: true }))
    )
    server.use(http.post(LAUNCHER("get_job"), () => HttpResponse.json({ job })))
    server.use(http.post(LAUNCHER("output_stream"), () => delay("infinite")))
    server.use(
      http.post(LAUNCHER("resource_utilization_stream"), () =>
        HttpResponse.json({ jobId: job.id, cpuPercent: 42, cpuTime: 42.1, virtualMemory: 9000, residentMemory: 4222 })
      )
    )
    const { findByText } = render(<JobDetailsPage jobId={job.id} />)

    // We should see some of the job details
    await findByText(job.name)

    // Utilization stats
    await findByText("42.00% (42.10s)")
    await findByText("4.12 GB")
    await findByText("8.79 GB")
  })

  it("smoke test w/ audited job", async () => {
    const model = MOCK_API_MODEL
    const job = MOCK_AUDITED_JOB
    server.use(http.get("/api/model", () => HttpResponse.json(model)))
    server.use(
      http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({ audited_jobs: [job], result: true }))
    )
    server.use(http.post(LAUNCHER("get_audited_job"), () => HttpResponse.json({ audited_job: job, result: true })))
    server.use(http.post(LAUNCHER("audited_job_output_stream"), () => delay("infinite")))
    server.use(
      http.post(LAUNCHER("get_auditing_details"), () =>
        HttpResponse.json({ audit_details: MOCK_AUDITED_JOB_DETAILS, result: true })
      )
    )
    const { findByText } = render(<JobDetailsPage jobId={job.id} />)

    // We should see some of the job details
    await findByText(job.name)

    // Audit Details
    await findByText("Audit Details")
    await findByText("Verified")
    await findByText("Yes")

    // System Tab
    const system = await findByText("System")
    const user = userEvent.setup()
    await user.click(system)
    await findByText("OS")
    await findByText(MOCK_AUDITED_JOB_DETAILS.environment.summary.os.name)

    // R Environment Tab
    const rEnv = await findByText("R Environment")
    await user.click(rEnv)
    await findByText("R Environment")
    await findByText(MOCK_AUDITED_JOB_DETAILS.environment.summary.r_environment.version)

    // User-defined Data Tab
    const userData = await findByText("User-defined Data")
    await user.click(userData)
    await findByText(MOCK_AUDITED_JOB_DETAILS.script_output.user_defined_data[0].file_name)
    await findByText(atob(MOCK_AUDITED_JOB_DETAILS.script_output.user_defined_data[0].file_contents))
  })

  it("smoke test: loading", async () => {
    const model = MOCK_API_MODEL
    const job = MOCK_API_MODEL.jobs[0]
    server.use(http.get("/api/model", () => HttpResponse.json(model)))
    server.use(
      http.post(SERVER("get_completed_audited_jobs"), () => HttpResponse.json({ audited_jobs: [], result: true }))
    )
    server.use(http.post(LAUNCHER("get_job"), () => delay("infinite")))
    const { findByTestId } = render(<JobDetailsPage jobId={job.id} />)

    // Loading indicator
    await findByTestId("loading")
  })

  it("smoke test: error", async () => {
    const model = MOCK_API_MODEL
    server.use(http.get("/api/model", () => HttpResponse.json(model)))
    server.use(http.post(SERVER("get_completed_audited_jobs"), () => delay("infinite")))
    server.use(http.post(LAUNCHER("get_job"), () => HttpResponse.error())) // get_job API call fails
    const { findByText } = render(<JobDetailsPage jobId="test-job-id" />)
    await findByText("Error loading job details.")
  })

  it("smoke test: not found", async () => {
    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    server.use(http.post(SERVER("get_completed_audited_jobs"), () => delay("infinite")))
    const { findByText } = render(<JobDetailsPage jobId="test-job-id" />) // job ID is not found in the model
    await findByText("Error loading job details.")
  })
})
