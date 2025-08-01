import { test, expect } from "@playwright/test"
import { GeneralLocatorsPage } from "../../playwright/pages/general_locators.page"
import { SessionDetailsPage } from "@/playwright/pages/session_details.page"

interface GetJobsRequest {
  method: string
  kwparams: {
    tags: string[]
  }
}

test("Session details is visible and has correct data", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  const session_details_page = new SessionDetailsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--default")
  const [request_get_jobs] = await Promise.all([
    page.waitForRequest((req) => req.url().includes("/api/launcher/get_jobs") && req.method() === "POST"),
    (await session_details_page.sessionDetailsButtonsBySessionName("example1")).click()
  ])
  const request_data_get_jobs = request_get_jobs.postDataJSON() as GetJobsRequest
  expect(request_data_get_jobs.method).toBe("get_jobs")
  expect(request_data_get_jobs.kwparams.tags).toBeTruthy()
  expect(request_data_get_jobs.kwparams.tags.length).toBe(1)
  expect(request_data_get_jobs.kwparams.tags[0]).toBeTruthy()
  await session_details_page.checkAllValuesOnSessionDetailsPage()
  await gen_locators.tab_by_name("Launcher Diagnostics").click()
  await expect(gen_locators.h3_exact_text("Error")).toBeVisible()
  await expect(gen_locators.exact_text("There was an error loading the jobs.")).toBeVisible()
  await gen_locators.tab_by_name("Session").click()
  await expect(gen_locators.h2_exact_text("example1")).toBeVisible()
  gen_locators.button_by_name("Force quit").click()
  const [request_kill_session] = await Promise.all([
    page.waitForRequest((req) => req.url().includes("/api/kill_sessions") && req.method() === "GET"),
    await session_details_page.confirm_force_quit_button.click()
  ])
  const url = new URL(request_kill_session.url())
  const session_id_param = url.searchParams.get("sessionIds")
  expect(session_id_param).toBeTruthy()
})

test("Session details dialog launcher diagnostics loading state", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  const session_details_page = new SessionDetailsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-session-details-dialog--loading")
  await gen_locators.wait_for_storybook_component_to_load()
  await session_details_page.session_details_dialog_jobs_tab.click()
  await expect(session_details_page.launcher_diagnostics_loading_spinner).toBeVisible()
})

test("Session details dialog launcher diagnostics empty state", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  const session_details_page = new SessionDetailsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-session-details-dialog--empty")
  await gen_locators.wait_for_storybook_component_to_load()
  await session_details_page.session_details_dialog_jobs_tab.click()
  await expect(gen_locators.exact_text("No jobs found.")).toBeVisible()
})

test("Session details dialog loads launcher diagnostics successfully", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  const session_details_page = new SessionDetailsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-session-details-dialog--default")
  await gen_locators.wait_for_storybook_component_to_load()
  await session_details_page.session_details_dialog_jobs_tab.click()
  await session_details_page.checkLauncherDiagnosticsTabFields()
})
