import { test, expect } from "@playwright/test"
import { NewHomePageGeneral } from "@/playwright/pages/new_homepage_general.page"

test("Header project tab", async ({ page }) => {
  const homepage = new NewHomePageGeneral(page)
  await page.goto("/iframe.html?path=/story/layout-header--default")
  // Click on "Projects" tab
  await homepage.projects_tab.click()
  await expect(homepage.projects_tab).toHaveAttribute("data-status", "active")
  await expect(homepage.projects_tab).toHaveAttribute("aria-current", "page")
})

test("Header Jobs tab", async ({ page }) => {
  const homepage = new NewHomePageGeneral(page)
  await page.goto("/iframe.html?path=/story/layout-header--default")
  // Click on "Jobs" tab
  await homepage.jobs_tab.click()
  await expect(homepage.jobs_tab).toHaveAttribute("data-status", "active")
  await expect(homepage.jobs_tab).toHaveAttribute("aria-current", "page")
})

test("Logo is clickable", async ({ page }) => {
  const homepage = new NewHomePageGeneral(page)
  await page.goto("/iframe.html?path=/story/layout-header--default")

  await homepage.logo_link.click()
  await expect(homepage.logo_link).toHaveAttribute("data-status", "active")
  await expect(homepage.logo_link).toHaveAttribute("aria-current", "page")
})

test("Current user dropdown", async ({ page }) => {
  const homepage = new NewHomePageGeneral(page)
  await page.goto("/iframe.html?path=/story/layout-header--default")
  // Find and trigger the dropdown
  await expect(homepage.current_user_dropdown).toBeVisible()
  await homepage.current_user_dropdown.click()

  // Sign out button should also be visible
  await expect(homepage.sign_out_link).toBeVisible()

  // Settings gear is visible but not active
  await expect(homepage.settings_gear_link).toBeVisible()
  await expect(homepage.settings_gear_link).not.toHaveAttribute("data-status")
  await expect(homepage.settings_gear_link).not.toHaveAttribute("aria-current")

  // Click the settings gear link
  await homepage.settings_gear_link.click()

  // Dropdown should now be closed
  await expect(homepage.settings_gear_link).not.toBeVisible()
  await expect(homepage.sign_out_link).not.toBeVisible()

  // Toggle dropdown open
  await homepage.current_user_dropdown.click()

  // Settings gear should now be active
  await expect(homepage.settings_gear_link).toBeVisible()
  await expect(homepage.settings_gear_link).toHaveAttribute("data-status", "active")
  await expect(homepage.settings_gear_link).toHaveAttribute("aria-current", "page")

  //  Click Sign Out link and check URL redirects to moch sign out endpoint
  await homepage.sign_out_link.click()
  await expect(page).toHaveURL(/api\/server\/auth-sign-out/)
})

test("Current username is present", async ({ page }) => {
  const homepage = new NewHomePageGeneral(page)
  await page.goto("/iframe.html?path=/story/layout-header--default")
  await expect(homepage.current_user_dropdown).toHaveText("User")
})
