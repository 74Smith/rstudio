import { test, expect, type Page } from "@playwright/test"
import { GeneralLocatorsPage } from "@/playwright/pages/general_locators.page"
interface Project {
  name: string
  display_name: string
}

interface Session {
  id: string
  label: string
  display_name: string
  activity_state: string
}

interface ProjectResponse {
  projects: Project[]
  sessions: Session[]
}

interface UpdateSessionLaunchParamsRequest {
  launch_parameters: {
    cluster: string
    name: string
  }
  session_id: string
}

interface LaunchSessionRequest {
  kwparams: {
    launch_parameters: {
      cluster: string
      name: string
    }
    session_url: string
    username: string
  }
  method: string
}

async function hide_column_check_visibility(page: Page, columnName: string, columnNames: string[]) {
  const always_visible_columns = ["Project", "Session"]
  await expect(page.getByRole("button", { name: "Column settings" })).toBeVisible()
  await page.getByRole("button", { name: "Column settings" }).click()
  if (always_visible_columns.includes(columnName)) {
    //  make sure that this column names are not in the checkbox dropdown
    await expect(page.getByRole("checkbox", { name: columnName })).toHaveCount(0)
    return
  }
  // Uncheck the checkbox for the column
  const checkbox = page.getByRole("checkbox", { name: columnName })
  await checkbox.click()
  // Check that the column is not visible
  for (const name of columnNames) {
    if (name === columnName) {
      await expect(page.getByRole("cell", { name: columnName, exact: true })).not.toBeVisible()
    } else {
      await expect(page.getByRole("cell", { name, exact: true })).toBeVisible()
    }
  }
  // close the column settings dialog
  await checkbox.click()
  await page.getByRole("button", { name: "Column settings" }).click()
}

test("Project tab: column visibility", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--fetched")
  await gen_locators.wait_for_storybook_component_to_load()
  const column_names = ["Directory", "Last used", "Created", "Runtime", "Status", "Owner"]
  const checkboxes = ["Directory", "Last used", "Created", "Runtime", "Status", "Owner"]
  for (const column_name of column_names) {
    await expect(page.getByRole("cell", { name: column_name, exact: true })).toBeVisible()
  }

  for (const checkbox of checkboxes) {
    await hide_column_check_visibility(page, checkbox, column_names)
  }
})

test("Project tab: selecting rows", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--fetched")
  await gen_locators.wait_for_storybook_component_to_load()
  // make sure the component is rendered
  await page.getByRole("row").first().waitFor({ state: "visible" })

  const checkboxes = page.getByRole("checkbox")
  const checkBoxesCount = await checkboxes.count()
  await expect(checkboxes).toHaveCount(checkBoxesCount)
  // select a checkbox and make sure the checkbox is selected
  for (let i = 0; i < checkBoxesCount; i++) {
    // Select the row and check the checkbox
    await checkboxes.nth(i).click()
    await expect(checkboxes.nth(i)).toBeChecked()
    // Unselect the row
    await checkboxes.nth(i).click()
    await expect(checkboxes.nth(i)).not.toBeChecked()
  }
})

test("Projects tab: No projects found", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--empty")
  await gen_locators.wait_for_storybook_component_to_load()
  const response = await page.waitForResponse((res) => res.url().includes("/api/model") && res.status() === 200)
  const responseData = (await response.json()) as ProjectResponse
  expect(responseData.projects).toEqual([])
  expect(responseData.sessions).toEqual([])
  await page.waitForSelector("text=No projects", { state: "visible" })
})

test("Projects tab polling status", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--polling")
  await gen_locators.wait_for_storybook_component_to_load()
  const status = page.getByRole("button", { name: /Finished|Suspending|Suspended/i })
  await expect(status).toHaveText("Finished")
  await expect(status).toHaveText("Suspending")
  await expect(status).toHaveText("Suspended")
})

// test("Projects tab: Correct IDE logo are shown", async ({ page }) => {
//   await page.goto("/iframe.html?path=/story/projects-tab-page--default")
//   const response = await page.waitForResponse((res) => res.url().includes("/api/model") && res.status() === 200)
//   const responseData = (await response.json()) as ProjectResponse
// // TODO: add checks for IDE logos to assert that correct logos are present for each session
// })

test("Suspending Bulk Sessions", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--suspending")
  await gen_locators.wait_for_storybook_component_to_load()
  // Active state
  await page.evaluate(() => {
    if (typeof window.setMockStep === "function") {
      window.setMockStep(0)
    }
  })
  await page.waitForResponse((res) => res.url().includes("/api/model"))
  // Select checkboxes, suspend and check if the backend request has correct session ids that were checked on the UI
  const checkboxes = page.getByRole("checkbox")
  const checkBoxesCount = await checkboxes.count()
  for (let i = 0; i < checkBoxesCount; i++) {
    await checkboxes.nth(i).click()
    await expect(checkboxes.nth(i)).toBeChecked()
  }
  const [request] = await Promise.all([
    page.waitForResponse((req) => req.url().includes("/api/suspend_sessions")),
    page.getByRole("button", { name: "Suspend", exact: true }).click()
  ])
  const url = new URL(request.url())
  const chosen_sessions_ids = url.searchParams.get("sessionIds")
  const session_ids = chosen_sessions_ids ? chosen_sessions_ids.split(",") : []
  const session_ids_count = session_ids.length
  expect(session_ids_count).toEqual(checkBoxesCount)
  // SUSPENDING state
  await page.evaluate(() => {
    if (typeof window.setMockStep === "function") {
      window.setMockStep(1)
    }
  })
  await page.waitForResponse((res) => res.url().includes("/api/model"))
  await expect(page.getByText("Suspending")).toHaveCount(3)
  // SUSPENDED state
  await page.evaluate(() => {
    if (typeof window.setMockStep === "function") {
      window.setMockStep(2)
    }
  })
  await page.waitForResponse((res) => res.url().includes("/api/model"))
  await expect(page.getByText("Suspended")).toHaveCount(3)
})

test("Resume Session", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-page--default")
  await gen_locators.wait_for_storybook_component_to_load()
  //  choose the suspended session
  await page.getByText("RStudio Pro Session 2", { exact: true }).click()
  expect(page.getByRole("tab", { name: "RStudio Pro" })).toBeVisible()
  await expect(page.getByRole("textbox", { name: "Session Name" })).toHaveValue("RStudio Pro Session 2")
  await expect(page.getByRole("combobox", { name: "Cluster" })).toBeVisible()
  await expect(page.getByText("Local")).toBeVisible()
  //  check if Launch button sends the correct requests with correct values
  const [request_update, request_start_session] = await Promise.all([
    page.waitForRequest((req) => req.url().includes("/api/update_session_launch_params") && req.method() === "POST"),
    page.waitForRequest((req) => req.url().includes("/api/launcher/launch_session") && req.method() === "POST"),
    page.getByRole("button", { name: "Launch" }).click()
  ])
  const requestDataUpdateSession = request_update.postDataJSON() as UpdateSessionLaunchParamsRequest
  const requestDataLaunchSession = request_start_session.postDataJSON() as LaunchSessionRequest
  expect(requestDataUpdateSession.launch_parameters.cluster).toBe("Local")
  expect(requestDataUpdateSession.launch_parameters.name).toBe("RStudio Pro Session 2")
  expect(requestDataUpdateSession.session_id).toBeTruthy()
  expect(requestDataLaunchSession.kwparams.launch_parameters.cluster).toBe("Local")
  expect(requestDataLaunchSession.kwparams.launch_parameters.name).toBe("RStudio Pro Session 2")
  expect(requestDataLaunchSession.kwparams.session_url).toBeTruthy()
  expect(requestDataLaunchSession.kwparams.username).toBe("brice")
  expect(requestDataLaunchSession.method).toBe("launch_session")
})
