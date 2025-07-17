import { test, expect } from "@playwright/test"

test("Header project tab", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/layout-header--default")
  const projectsTab = page.getByRole("link", { name: "Projects" })
  // Click on "Projects" tab
  await projectsTab.click()
  await expect(projectsTab).toHaveAttribute("data-status", "active")
  await expect(projectsTab).toHaveAttribute("aria-current", "page")
})

test("Header Jobs tab", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/layout-header--default")
  const jobsTab = page.getByRole("link", { name: "Jobs" })
  // Click on "Jobs" tab
  await jobsTab.click()
  await expect(jobsTab).toHaveAttribute("data-status", "active")
  await expect(jobsTab).toHaveAttribute("aria-current", "page")
})

test("Logo is clickable", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/layout-header--default")
  const logoLink = page.locator("//*[@id='posit-logo']/../..")

  await logoLink.click()
  await expect(logoLink).toHaveAttribute("data-status", "active")
  await expect(logoLink).toHaveAttribute("aria-current", "page")
})

test("Settings gear is clickable", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/layout-header--default")
  // Find and trigger the dropdown
  const username = page.getByText("User")
  await expect(username).toBeVisible()
  await username.click()

  // Find the settings page link
  const settingsGearink = page.locator("a[href='/settings']")

  // Sign out button should also be visible
  const signOutLink = page.locator("form[action='/api/server/auth-sign-out']")
  await expect(signOutLink).toBeVisible()

  // Settings gear is visible but not active
  await expect(settingsGearink).toBeVisible()
  await expect(settingsGearink).not.toHaveAttribute("data-status")
  await expect(settingsGearink).not.toHaveAttribute("aria-current")

  // Click the settings gear link
  await settingsGearink.click()

  // Dropdown should now be closed
  await expect(settingsGearink).not.toBeVisible()
  await expect(signOutLink).not.toBeVisible()

  // Toggle dropdown open
  await username.click()

  // Settings gear should now be active
  await expect(settingsGearink).toBeVisible()
  await expect(settingsGearink).toHaveAttribute("data-status", "active")
  await expect(settingsGearink).toHaveAttribute("aria-current", "page")
})

test("Current username is present", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/layout-header--default")
  const username = page.getByText("User")
  await expect(username).toBeVisible()
})
