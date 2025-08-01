import { test, expect } from "@playwright/test"
import { ToastsPage } from "@/playwright/pages/toasts.page"
import { GeneralLocatorsPage } from "@/playwright/pages/general_locators.page"

test("Abnormal Exit Toast", async ({ page }) => {
  const toastsPage = new ToastsPage(page)
  const genLocators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/monitor-monitor--abnormal-exit")
  await expect(toastsPage.abnormal_exit_toast).toBeVisible({ timeout: 5000 })
  await expect(toastsPage.one_abnormal_exit_description).toBeVisible()
  await expect(toastsPage.details_button).toBeVisible()
  await expect(toastsPage.dismiss_button).toBeVisible()
  await toastsPage.details_button.click()
  await expect(genLocators.h2_exact_text("Abnormal exits")).toBeVisible()
  await expect(genLocators.exact_text("Jobs that have exited abnormally")).toBeVisible()
  await expect(genLocators.h2_exact_text("Job 1")).toBeVisible()
  const jobDetailsFields = ["Cluster", "Status", "Submitted", "Working directory", "Arguments", "Tags"]
  for (const field of jobDetailsFields) {
    await expect(genLocators.exact_text(field)).toBeVisible()
  }
  await expect(page.getByText("Finished").first()).toBeVisible()
  await expect(page.getByLabel("Abnormal exits").getByRole("button", { name: "Details", exact: true })).toBeVisible()
  await expect(page.getByRole("button").filter({ hasText: /^$/ })).toBeVisible()
  await page.keyboard.press("Escape")
  await toastsPage.abnormal_exit_toast.waitFor({ state: "hidden" })
})

test("Two Abnormal Exits Toast", async ({ page }) => {
  const toastsPage = new ToastsPage(page)
  const genLocators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/monitor-monitor--multiple-abnormal-exits")
  await expect(toastsPage.abnormal_exit_toast).toBeVisible({ timeout: 5000 })
  await expect(toastsPage.one_abnormal_exit_description).toBeVisible()
  await expect(toastsPage.two_abnormal_exits_description).toBeVisible({ timeout: 5000 })
  await expect(toastsPage.details_button).toBeVisible()
  await expect(toastsPage.dismiss_button).toBeVisible()
  await toastsPage.details_button.click()
  await expect(genLocators.h2_exact_text("Abnormal exits")).toBeVisible()
  await expect(genLocators.exact_text("Jobs that have exited abnormally")).toBeVisible()
  await expect(genLocators.h2_exact_text("Job 1")).toBeVisible()
  await expect(genLocators.h2_exact_text("Job 2")).toBeVisible()
  await page.keyboard.press("Escape")
  await toastsPage.abnormal_exit_toast.waitFor({ state: "hidden" })
})
