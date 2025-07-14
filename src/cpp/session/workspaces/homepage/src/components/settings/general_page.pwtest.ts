import { test, expect, chromium } from "@playwright/test"
import { GeneralLocatorsPage } from "../../playwright/pages/general_locators.page"
import { GeneralSettingsPage } from "../../playwright/pages/general_settings.page"

test.skip("General page settings", async ({ page }) => {
  const theme_options = ["System", "Light", "Dark", "Posit", "High Contrast"]
  const generalLocators = new GeneralLocatorsPage(page)
  const generalSettings = new GeneralSettingsPage(page)
  await page.goto("/iframe.html?path=/story/settings-general-page--default")
  await expect(generalLocators.h1_exact_text("Settings")).toBeVisible()
  await expect(generalLocators.exact_text("Manage your account settings and preferences.")).toBeVisible()
  await expect(generalLocators.exact_text("Account Info")).toBeVisible()
  await expect(generalLocators.exact_text("Information about your account.")).toBeVisible()
  await expect(generalLocators.exact_text("Username")).toBeVisible()
  await expect(generalLocators.exact_text("brice")).toBeVisible()
  await expect(generalLocators.button_by_name("Sign Out")).toBeVisible()
  await expect(generalLocators.button_by_name("Sign Out")).toBeEnabled()
  await expect(generalLocators.exact_text("Appearance")).toBeVisible()
  await expect(generalLocators.exact_text("Customize how the application looks.")).toBeVisible()
  await expect(generalLocators.exact_text("Theme")).toBeVisible()
  await expect(generalLocators.exact_text("Select your preferred theme.")).toBeVisible()
  await expect(generalLocators.combobox_by_name("Theme selection")).toBeVisible()
  await generalLocators.combobox_by_name("Theme selection").click()
  for (const theme of theme_options) {
    await expect(generalLocators.option_by_name(theme)).toBeVisible()
  }
  await generalLocators.option_by_name("Dark").click()
  await expect(generalLocators.exact_text("Sessions")).toBeVisible()
  await expect(generalLocators.exact_text("Configure how you receive session notifications.")).toBeVisible()
  await expect(generalLocators.exact_text("Auto-join Sessions")).toBeVisible()
  await expect(generalLocators.exact_text("Automatically join sessions when they are ready")).toBeVisible()
  await expect(generalSettings.auto_join_session_toggle).toBeVisible()
  await expect(generalSettings.auto_join_session_toggle).toBeEnabled()
  await expect(generalSettings.auto_join_session_toggle).toHaveAttribute("data-state", "checked")
  await generalSettings.auto_join_session_toggle.click()
  await expect(generalSettings.auto_join_session_toggle).toHaveAttribute("data-state", "unchecked")
  await expect(generalLocators.exact_text("Notify when Sessions are ready")).toBeVisible()
  await expect(generalLocators.exact_text("Send notification when ready")).toBeVisible()
  await expect(generalSettings.notify_when_session_ready_toggle).toBeVisible()
  await expect(generalSettings.notify_when_session_ready_toggle).toBeEnabled()
  await expect(generalSettings.notify_when_session_ready_toggle).toHaveAttribute("data-state", "unchecked")
})

test("General page settings - enable notifications", async ({ page }) => {
  const isCI = process.env.CI === "true"
  const browser = await chromium.launch({ headless: isCI })
  const context = await browser.newContext()
  // Force "granted" for Notification.permission
  await context.addInitScript(() => {
    Object.defineProperty(Notification, "permission", {
      get: () => "granted"
    })
    Notification.requestPermission = async () => "granted"
  })
  page = await context.newPage()
  // Go to Storybook component page
  await page.goto("http://localhost:3043/iframe.html?path=/story/settings-general-page--force-enable-notifications")
  // Optionally wait for Storybook root
  await page.waitForSelector("#storybook-root", { state: "visible" })
  // Confirm the toggle starts unchecked
  const toggle = page.locator("#modal-notification-button")
  await expect(toggle).toHaveAttribute("data-state", "unchecked")
  // Click toggle to enable notifications
  await toggle.click()
  // Verify it toggled correctly
  await expect(toggle).toHaveAttribute("data-state", "checked")
  await context.close()
})

test.skip("General page setting - disabled notifications error message", async ({ page }) => {
  const generalLocators = new GeneralLocatorsPage(page)
  const generalSettings = new GeneralSettingsPage(page)
  const error_message = generalLocators.contains_text("*Browser has disabled notifications ")
  await page.goto("/iframe.html?path=/story/settings-general-page--default")
  for (let i = 0; i < 5; i++) {
    await generalSettings.notify_when_session_ready_toggle.click()
    if (await error_message.isVisible().catch(() => false)) {
      break
    }
    await page.waitForTimeout(100)
  }
  await expect(error_message).toBeVisible()
})
