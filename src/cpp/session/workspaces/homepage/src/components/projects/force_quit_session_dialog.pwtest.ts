import { test, expect } from "@playwright/test"
import { ForceQuitDialogPage } from "@/playwright/pages/force_quit_dialog.page"

test("Force Quit success state", async ({ page }) => {
  const force_quit_dialog_page = new ForceQuitDialogPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-session-details-dialog-force-quit-session-dialog--default")
  await force_quit_dialog_page.force_quit_button.isVisible()
  await force_quit_dialog_page.force_quit_button.click()
  await force_quit_dialog_page.checkForceQuitDialogFields()
  await force_quit_dialog_page.confirm_force_quit_button.click()
  await expect(force_quit_dialog_page.loading_force_quit_spinner).toBeVisible()
  await expect(force_quit_dialog_page.force_quit_button).toBeDisabled()
  await expect(force_quit_dialog_page.force_quit_dialog_header).not.toBeVisible()
})

test("Force Quit loading state", async ({ page }) => {
  const force_quit_dialog_page = new ForceQuitDialogPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-session-details-dialog-force-quit-session-dialog--loading")
  await force_quit_dialog_page.force_quit_button.isVisible()
  await force_quit_dialog_page.force_quit_button.click()
  await force_quit_dialog_page.checkForceQuitDialogFields()
  await force_quit_dialog_page.confirm_force_quit_button.click()
  await expect(force_quit_dialog_page.loading_force_quit_spinner).toBeVisible()
  await expect(force_quit_dialog_page.force_quit_button).toBeDisabled()
  await expect(force_quit_dialog_page.force_quit_dialog_header).toBeVisible()
})

test("Force Quit error state", async ({ page }) => {
  const force_quit_dialog_page = new ForceQuitDialogPage(page)
  await page.goto("/iframe.html?path=/story/projects-tab-session-details-dialog-force-quit-session-dialog--error")
  await force_quit_dialog_page.force_quit_button.isVisible()
  await force_quit_dialog_page.force_quit_button.click()
  await force_quit_dialog_page.checkForceQuitDialogFields()
  await force_quit_dialog_page.confirm_force_quit_button.click()
  await expect(force_quit_dialog_page.loading_force_quit_spinner).toBeVisible()
  await expect(force_quit_dialog_page.force_quit_button).toBeDisabled()
  await expect(page.getByText("Failed to force quit session")).toBeVisible()
  await expect(page.getByText("There was an unexpected error attempting to force quit the session.")).toBeVisible()
})
