import type { Page, Locator } from "@playwright/test"
import { expect } from "@playwright/test"

export class SessionDetailsPage {
  readonly page: Page
  readonly session_details_dialog_session_tab: Locator
  readonly session_details_dialog_jobs_tab: Locator
  readonly launcher_diagnostics_details_button: Locator
  readonly launcher_diagnostics_finished_label: Locator
  readonly launcher_diagnostics_details_new_tab: Locator
  readonly launcher_diagnostics_loading_spinner: Locator
  readonly confirm_force_quit_button: Locator

  constructor(page: Page) {
    this.page = page
    this.session_details_dialog_session_tab = page.getByRole("tab", { name: "Session" })
    this.session_details_dialog_jobs_tab = page.getByRole("tab", { name: "Launcher Diagnostics" })
    this.launcher_diagnostics_details_button = page.getByRole("button", { name: "Details", exact: true })
    this.launcher_diagnostics_finished_label = page
      .locator("div")
      .filter({ hasText: /^FinishedDetails$/ })
      .getByLabel("Finished")
    this.launcher_diagnostics_details_new_tab = page.getByRole("button").filter({ hasText: /^$/ })
    this.launcher_diagnostics_loading_spinner = page.getByTestId("loading-indicator")
    this.confirm_force_quit_button = page.getByTestId("confirm-force-quit-button")
  }

  async sessionDetailsButtonsBySessionName(sessionName: string) {
    return this.page.locator(`[aria-label*="${sessionName}"] > [data-testid*="cell-actions"] button`)
  }

  async checkAllValuesOnSessionDetailsPage() {
    expect(this.session_details_dialog_session_tab).toBeVisible()
    expect(this.session_details_dialog_jobs_tab).toBeVisible()
    expect(this.page.getByRole("heading", { name: "example1" })).toBeVisible()
    expect(this.page.getByText("Working directory")).toBeVisible()
    expect(this.page.getByText("R Version")).toBeVisible()
    expect(this.page.getByLabel("Session Details").getByText("Status")).toBeVisible()
    expect(this.page.getByLabel("Session Details").getByText("Created")).toBeVisible()
    expect(this.page.getByLabel("Session Details").getByText("Last used")).toBeVisible()
    expect(this.page.getByRole("button", { name: "Force quit" })).toBeEnabled()
  }

  async checkLauncherDiagnosticsTabFields() {
    expect(this.session_details_dialog_jobs_tab).toBeVisible()
    expect(this.page.getByRole("heading", { name: "Session a12d4731(brice) -" })).toBeVisible()
    expect(this.page.getByText("Job ID")).toBeVisible()
    expect(this.page.getByText("Exit code")).toBeVisible()
    expect(this.page.getByText("Host")).toBeVisible()
    expect(this.page.getByText("Cluster")).toBeVisible()
    expect(this.page.getByText("Status")).toBeVisible()
    expect(this.page.getByText("Submitted")).toBeVisible()
    expect(this.page.getByText("Last updated")).toBeVisible()
    expect(this.page.getByText("Working directory")).toBeVisible()
    expect(this.page.getByText("Tags")).toBeVisible()
    expect(this.launcher_diagnostics_details_button).toBeVisible()
    expect(this.launcher_diagnostics_finished_label).toBeVisible()
    expect(this.launcher_diagnostics_details_new_tab).toBeVisible()
  }
}
