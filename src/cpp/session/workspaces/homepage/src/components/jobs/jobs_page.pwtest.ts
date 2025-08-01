import { test, expect } from "@playwright/test"
import { JobsTabPage } from "@/playwright/pages/jobs_tab.page"
import { GeneralLocatorsPage } from "@/playwright/pages/general_locators.page"

interface AuditedJobsRequest {
  method: string
  params: [{ offset: number; limit: number }]
}

test("Jobs page displays correctly all values", async ({ page }) => {
  const jobs_tab_page = new JobsTabPage(page)
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/jobs-tab-page--fetched")
  //  make sure the component is fully loaded
  await gen_locators.wait_for_storybook_component_to_load()
  //  check all visible columsn are present
  const jobs_column_names = ["Name", "Status", "Duration", "Start Time", "Language", "Host", "Cluster"]
  await jobs_tab_page.all_jobs_column_name_are_present(jobs_column_names)
  //  check checkboxes are present in column settings dropdown
  const checkboxes = ["Status", "Duration", "Start Time", "Language", "Host", "Cluster"]
  for (const checkbox of checkboxes) {
    await jobs_tab_page.hide_jobs_column_check_visibility(checkbox, jobs_column_names)
  }
  // check additional columns are visible in column settings dropdown
  const additional_column_checkboxes = ["Job ID", "Queue", "Image"]
  await jobs_tab_page.job_column_setting.click()
  for (const checkbox of additional_column_checkboxes) {
    await expect(jobs_tab_page.gen_locators.checkbox_by_name(checkbox)).toBeVisible()
  }
  const rows = jobs_tab_page.job_page_rows
  await expect(rows).toHaveCount(3)
  const fist_row_text = await rows.first().textContent()
  await expect(jobs_tab_page.audited_job_icon).toBeVisible()
  expect(fist_row_text).toContain("sleep.R")
  expect(fist_row_text).toContain("Finished")
  expect(fist_row_text).toContain("00:02:00")
  expect(fist_row_text).toMatch(/\d+\s+days ago/)
  expect(fist_row_text).toContain("Local")
})

test("Empty jobs table shows correct message", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/jobs-tab-page--empty")
  await expect(gen_locators.exact_text("No jobs found.")).toBeVisible()
})

test("Jobs loading shows correct message", async ({ page }) => {
  const [request_audited_jobs] = await Promise.all([
    page.waitForRequest(
      (req) => req.url().includes("/api/server/get_completed_audited_jobs") && req.method() === "POST"
    ),
    await page.goto("/iframe.html?path=/story/jobs-tab-page--loading")
  ])
  const requestDataAuditedJobs = request_audited_jobs.postDataJSON() as AuditedJobsRequest
  expect(requestDataAuditedJobs).toEqual({
    method: "get_completed_audited_jobs",
    params: [{ offset: expect.any(Number), limit: expect.any(Number) }]
  })

  await expect(page.getByTestId("loading-indicator")).toBeVisible()
})

test("Jobs loading error shows correct message", async ({ page }) => {
  const jobs_tab_page = new JobsTabPage(page)
  const [request_audited_jobs] = await Promise.all([
    page.waitForRequest(
      (req) => req.url().includes("/api/server/get_completed_audited_jobs") && req.method() === "POST"
    ),
    await page.goto("/iframe.html?path=/story/jobs-tab-page--error")
  ])
  const requestDataAuditedJobs = request_audited_jobs.postDataJSON() as AuditedJobsRequest
  expect(requestDataAuditedJobs).toEqual({
    method: "get_completed_audited_jobs",
    params: [{ offset: expect.any(Number), limit: expect.any(Number) }]
  })
  await expect(page.getByRole("heading", { name: "Error" })).toBeVisible()
  await expect(page.getByText("There was an error loading the jobs.")).toBeVisible()
  await expect(jobs_tab_page.retry_button).toBeVisible()
})
