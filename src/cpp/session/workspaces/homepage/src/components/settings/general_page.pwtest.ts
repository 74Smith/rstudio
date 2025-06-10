import { test, expect, chromium } from "@playwright/test"
import { GeneralLocatorsPage } from "../../playwright/pages/general_locators.page"
import fs from "fs"
import path from "path"
import os from "os"

test("General page settings", async ({ page }) => {
  const theme_options = ["System", "Light", "Dark", "Posit", "High Contrast"]
  const generalLocators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/settings-general-page--default")
  await expect(generalLocators.h2_exact_text("General Settings")).toBeVisible()
  await expect(generalLocators.h3_exact_text("Theme")).toBeVisible()
  await expect(generalLocators.h3_exact_text("Session")).toBeVisible()
  await expect(generalLocators.combobox_by_name("Theme selection")).toBeVisible()
  await generalLocators.combobox_by_name("Theme selection").click()
  for (const theme of theme_options) {
    await expect(generalLocators.option_by_name(theme)).toBeVisible()
  }
  await generalLocators.option_by_name("Dark").click()
  await expect(generalLocators.button_by_name("Join session when ready")).toBeVisible()
  await expect(generalLocators.checkbox_by_name("Join session when ready")).toHaveAttribute("data-state", "checked")
  await generalLocators.checkbox_by_name("Join session when ready").click()
  await expect(generalLocators.checkbox_by_name("Join session when ready")).toHaveAttribute("data-state", "unchecked")
  await expect(generalLocators.button_by_name("Send notification when ready")).toBeVisible()
})

test("General page settings - enable notifications", async ({ page }) => {
  const userDataDir = fs.mkdtempSync(path.join(os.tmpdir(), "playwright-user-data-"))
  const context = await chromium.launchPersistentContext(userDataDir, {
    headless: false
  })
  page = await context.newPage()
  await page.goto("/iframe.html?path=/story/settings-general-page--force-enable-notifications")
  await expect(page.getByRole("heading", { name: "General Settings", level: 2 })).toBeVisible()
  await expect(page.getByRole("checkbox", { name: "Send notification when ready" })).toBeVisible()
  await expect(page.getByRole("checkbox", { name: "Send notification when ready" })).toHaveAttribute(
    "data-state",
    "unchecked"
  )
  await context.grantPermissions(["notifications"], { origin: "http://localhost:3043" })
  await page.getByRole("checkbox", { name: "Send notification when ready" }).click()
  await expect(page.getByRole("checkbox", { name: "Send notification when ready" })).toHaveAttribute(
    "data-state",
    "checked"
  )
  await context.close()
  fs.rmSync(userDataDir, { recursive: true, force: true }) // Clean up the user data directory
})

test("General page settings - user does not allow notifications", async ({ page }) => {
  const userDataDir = fs.mkdtempSync(path.join(os.tmpdir(), "playwright-user-data-"))
  const context = await chromium.launchPersistentContext(userDataDir, {
    headless: false
  })
  page = await context.newPage()
  // user blocks notifications
  await context.grantPermissions([], { origin: "http://localhost:3043" })
  await page.addInitScript(() => {
    Object.defineProperty(Notification, "permission", {
      get: () => "denied"
    })
    Notification.requestPermission = async () => "denied"
  })
  await page.goto("/iframe.html?path=/story/settings-general-page--force-enable-notifications")
  await page.evaluate(() => Notification.requestPermission())
  await expect(page.getByRole("heading", { name: "General Settings", level: 2 })).toBeVisible()
  await expect(page.getByRole("checkbox", { name: "Send notification when ready" })).toBeVisible()
  await expect(page.getByRole("checkbox", { name: "Send notification when ready" })).toHaveAttribute(
    "data-state",
    "unchecked"
  )
  await page.getByRole("checkbox", { name: "Send notification when ready" }).click()
  await expect(page.getByRole("checkbox", { name: "Send notification when ready" })).toHaveAttribute(
    "data-state",
    "unchecked"
  )
  await context.close()
  fs.rmSync(userDataDir, { recursive: true, force: true }) // Clean up the user data directory
})

test("General page setting - disabled notifications error message", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/settings-general-page--default")
  const send_notifications_button = page.getByRole("button", { name: "Send notification when ready" })
  for (let i = 0; i < 5; i++) {
    await send_notifications_button.click()
    const error_message = page.getByText("Browser has disabled notifications", { exact: true })
    if (await error_message.isVisible().catch(() => false)) {
      break
    }
    await page.waitForTimeout(100)
  }
  await expect(page.getByText("Browser has disabled notifications", { exact: true })).toBeVisible()
})
