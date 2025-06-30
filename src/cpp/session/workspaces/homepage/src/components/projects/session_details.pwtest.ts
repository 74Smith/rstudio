import { test, expect } from "@playwright/test"
import { GeneralLocatorsPage } from "../../playwright/pages/general_locators.page"
import { SessionDetailsPage } from "@/playwright/pages/session_details.page"

interface GetJobsRequest {
  method: string
  kwparams: {
    tags: string[]
  }
}

test.skip("Session details is visible and has correct data", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  const session_details_page = new SessionDetailsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--default")
  const [request_get_jobs] = await Promise.all([
    page.waitForRequest((req) => req.url().includes("/api/launcher/get_jobs") && req.method() === "POST"),
    gen_locators.exact_text("Details").first().click()
  ])
  const request_data_get_jobs = request_get_jobs.postDataJSON() as GetJobsRequest
  expect(request_data_get_jobs.method).toBe("get_jobs")
  expect(request_data_get_jobs.kwparams.tags).toBeTruthy()
  expect(request_data_get_jobs.kwparams.tags.length).toBe(1)
  expect(request_data_get_jobs.kwparams.tags[0]).toBeTruthy()
  await session_details_page.checkAllValuesOnSessionDetailsPage()
  await gen_locators.tab_by_name("Launcher Diagnostics").click()
  expect(gen_locators.exact_text("Error loading jobs")).toBeVisible()
  await gen_locators.tab_by_name("Session").click()
  expect(gen_locators.h2_exact_text("example1")).toBeVisible()
  const [request_kill_session] = await Promise.all([
    page.waitForRequest((req) => req.url().includes("/api/kill_sessions") && req.method() === "GET"),
    gen_locators.button_by_name("Force quit").click()
  ])
  const url = new URL(request_kill_session.url())
  const session_id_param = url.searchParams.get("sessionIds")
  expect(session_id_param).toBeTruthy()
})
