import { test, expect } from "@playwright/test"

test("Suspend failure shows correct error message", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-table-actions--suspend-failed")
  await page.getByRole("button", { name: "Suspend" }).click()
  await expect(page.getByText("Error suspending sessions")).toBeVisible()
  await page.getByRole("button", { name: "Dismiss" }).click()
  await expect(page.getByText("Error suspending session")).not.toBeVisible()
})

test("Quit session failure shows correct error message", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-table-actions--quit-failed")
  await page.getByRole("button", { name: "Quit" }).click()
  await expect(page.getByText("Error quitting sessions")).toBeVisible()
  await page.getByRole("button", { name: "Dismiss" }).click()
  await expect(page.getByText("Error quitting sessions")).not.toBeVisible()
})
