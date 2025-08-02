import type { Page, Locator } from "@playwright/test"
import { expect } from "@playwright/test"

export class ForceQuitDialogPage {
  readonly page: Page
  readonly force_quit_button: Locator
  readonly confirm_force_quit_button: Locator
  readonly cancel_button: Locator
  readonly loading_force_quit_spinner: Locator
  readonly force_quit_dialog_header: Locator

  constructor(page: Page) {
    this.page = page
    this.force_quit_button = page.getByRole("button", { name: "Force quit" })
    this.confirm_force_quit_button = page.getByTestId("confirm-force-quit-button")
    this.cancel_button = page.getByRole("button", { name: "Cancel" })
    this.loading_force_quit_spinner = page.locator('button:has-text("Force Quit") svg > circle')
    this.force_quit_dialog_header = page.getByRole("heading", { name: "Force Quit" })
  }

  async checkForceQuitDialogFields() {
    expect(this.force_quit_dialog_header).toBeVisible()
    expect(this.page.getByText("Forcefully quit an unresponsive session")).toBeVisible()
    expect(
      this.page.getByText("This operation is destructive and may result in an unpredictable state. Use with caution.")
    ).toBeVisible()
    expect(this.force_quit_button).toBeVisible()
    expect(this.cancel_button).toBeVisible()
  }
}
