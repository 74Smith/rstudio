import { test, expect, type Page } from "@playwright/test"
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

async function hide_column_check_visibility(page: Page, columnName: string, columnNames: string[]) {
  await page.getByRole("button", { name: "Column settings" }).click()
  // Uncheck the checkbox for the column
  const checkbox = page.getByRole("checkbox", { name: columnName })
  await checkbox.click()

  // Check that the column is not visible
  for (const name of columnNames) {
    if (name === columnName) {
      await expect(page.getByRole("cell", { name })).not.toBeVisible()
    } else {
      await expect(page.getByRole("cell", { name })).toBeVisible()
    }
  }
  // close the column settings dialog
  await checkbox.click()
  await page.getByRole("button", { name: "Column settings" }).click()
}

test("Project tab: column visibility", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-page--fetched")
  const column_names = [
    "Project name",
    "Session name",
    "Directory",
    "Last used",
    "Created",
    "Runtime",
    "Status",
    "Owner"
  ]
  const checkboxes = ["Project name", "Session name", "Directory", "Last used", "Created", "Runtime", "Status", "Owner"]
  for (const column_name of column_names) {
    await expect(page.getByRole("cell", { name: column_name })).toBeVisible()
  }

  for (const checkbox of checkboxes) {
    await hide_column_check_visibility(page, checkbox, column_names)
  }
})

test("Project tab: selecting rows", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-page--fetched")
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
  await page.goto("/iframe.html?path=/story/projects-tab-page--empty")
  const response = await page.waitForResponse((res) => res.url().includes("/api/model") && res.status() === 200)
  const responseData = (await response.json()) as ProjectResponse
  expect(responseData.projects).toEqual([])
  expect(responseData.sessions).toEqual([])
  expect(page.getByText("No projects found!")).toBeVisible()
})

test("Projects tab polling status", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-page--polling")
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
  await page.goto("/iframe.html?path=/story/projects-tab-page--suspending")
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
