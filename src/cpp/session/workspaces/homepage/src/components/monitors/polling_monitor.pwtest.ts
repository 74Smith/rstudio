import { test, expect } from "@playwright/test"
import { GeneralLocatorsPage } from "../../playwright/pages/general_locators.page"

test.skip("Polling failure without recovery", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/polling-monitor--default")
  await page.pause()
  await gen_locators.wait_for_storybook_component_to_load()
  //    wait for warning message to appear
  await expect(gen_locators.exact_text("The server cannot be reached. Attempting to reconnect...")).toBeVisible({
    timeout: 5_000
  })
  await expect(page.getByRole("heading", { name: "Disconnected from Workbench" })).toBeVisible({ timeout: 10_000 })
  await expect(page.locator("p[data-slot='alert-dialog-description']")).toHaveText(
    "The server cannot be reached. Retrying ..."
  )
  await expect(page.getByRole("button", { name: "Retry Now" })).toBeDisabled()
  await expect(page.locator("p[data-slot='alert-dialog-description']")).toHaveText(
    /The server cannot be reached\. Retrying in \d+ seconds\.\.\./,
    { timeout: 5_000 }
  )
  await expect(page.getByRole("button", { name: "Retry Now" })).toBeVisible()
  await expect(page.getByRole("button", { name: "Retry Now" })).toBeEnabled()
  await expect(page.getByRole("button", { name: "Close" })).toBeVisible()
  await page.getByRole("button", { name: "Close" }).click()
  await expect(page.getByRole("heading", { name: "Disconnected from Workbench" })).not.toBeVisible()
})

test("Polling failure with warning message and successful recovery", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/polling-monitor--recovery-after-warn")
  await gen_locators.wait_for_storybook_component_to_load()
  await expect(gen_locators.exact_text("The server cannot be reached. Attempting to reconnect...")).toBeVisible({
    timeout: 5_000
  })
  await expect(gen_locators.exact_text("The server cannot be reached. Attempting to reconnect...")).not.toBeVisible({
    timeout: 15_000
  })
  await expect(page.getByRole("heading", { name: "Disconnected from Workbench" })).not.toBeVisible()
})

test("Polling failure with warning, then error and successful recovery", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/polling-monitor--recovery-after-error")
  await gen_locators.wait_for_storybook_component_to_load()
  await expect(gen_locators.exact_text("The server cannot be reached. Attempting to reconnect...")).toBeVisible({
    timeout: 5_000
  })
  await expect(gen_locators.exact_text("The server cannot be reached. Attempting to reconnect...")).not.toBeVisible({
    timeout: 15_000
  })
  await expect(page.getByRole("heading", { name: "Disconnected from Workbench" })).toBeVisible({ timeout: 10_000 })
  await expect(page.getByRole("button", { name: "Retry Now" })).toBeDisabled()
  await expect(page.getByRole("heading", { name: "Disconnected from Workbench" })).not.toBeVisible({ timeout: 10_000 })
})

test("Successful polling", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/polling-monitor--only-success")
  await gen_locators.wait_for_storybook_component_to_load()
  await expect(gen_locators.exact_text("The server cannot be reached. Attempting to reconnect...")).not.toBeVisible({
    timeout: 10_000
  })
  await expect(page.getByRole("heading", { name: "Disconnected from Workbench" })).not.toBeVisible({ timeout: 10_000 })
})
