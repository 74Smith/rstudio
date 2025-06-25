import { test, expect } from "@playwright/test"
import { JobsTabPage } from "@/playwright/pages/jobs_tab.page"
import { GeneralLocatorsPage } from "@/playwright/pages/general_locators.page"

interface AuditedJobsRequest {
  method: string
  params: [{ offset: number; limit: number }]
}

interface StatusStreamRequest {
  method: string
  params: [string, string]
}

test("Jobs page displays correctly all values", async ({ page }) => {
  const jobs_tab_page = new JobsTabPage(page)
  await page.goto("/iframe.html?path=/story/jobs-tab-page--fetched")
  const jobs_column_names = ["Job Name", "Job Status", "Duration", "Start Time", "Language", "Image", "Cluster Name"]
  await jobs_tab_page.all_jobs_column_name_are_present(jobs_column_names)
  const checkboxes = ["Job Status", "Duration", "Start Time", "Language", "Image", "Cluster Name"]
  for (const checkbox of checkboxes) {
    await jobs_tab_page.hide_jobs_column_check_visibility(checkbox, jobs_column_names)
  }
  const rows = jobs_tab_page.job_page_rows
  await expect(rows).toHaveCount(3)
  const fist_row_text = await rows.first().textContent()
  const audited_job_icon = jobs_tab_page.get_audited_job_icon_by_row_index(0)
  expect(audited_job_icon).toBeVisible()
  expect(fist_row_text).toContain("sleep.R")
  expect(fist_row_text).toContain("Finished")
  expect(fist_row_text).toContain("00:02:00")
  expect(fist_row_text).toMatch(/\d+\s+days ago/)
  expect(fist_row_text).toContain("Local")
})

test("Empty jobs table shows correct message", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/jobs-tab-page--empty")
  await expect(gen_locators.exact_text("No jobs found!")).toBeVisible()
})

test("Jobs loading error shows correct message", async ({ page }) => {
  const [request_audited_jobs, request_status_stream] = await Promise.all([
    page.waitForRequest(
      (req) => req.url().includes("/api/server/get_completed_audited_jobs") && req.method() === "POST"
    ),
    page.waitForRequest((req) => req.url().includes("/api/launcher/status_stream") && req.method() === "POST"),
    await page.goto("/iframe.html?path=/story/jobs-tab-page--loading")
  ])
  const requestDataAuditedJobs = request_audited_jobs.postDataJSON() as AuditedJobsRequest
  const requestDataStatusStream = request_status_stream.postDataJSON() as StatusStreamRequest
  expect(requestDataAuditedJobs).toEqual({
    method: "get_completed_audited_jobs",
    params: [{ offset: expect.any(Number), limit: expect.any(Number) }]
  })
  await expect(page.getByText("Error loading jobs!")).toBeVisible()
  expect(requestDataStatusStream).toEqual({
    method: "status_stream",
    params: [expect.stringMatching(/^.*$/), expect.stringMatching(/^.*$/)]
  })
})
