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
  const settingsGearink = page.locator("a[href='/settings']")

  await settingsGearink.click()
  await expect(settingsGearink).toHaveAttribute("data-status", "active")
  await expect(settingsGearink).toHaveAttribute("aria-current", "page")
})

test("Current username is present", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/layout-header--default")
  const username = page.getByText("Brice")
  await expect(username).toBeVisible()
})
