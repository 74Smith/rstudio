import type { Page } from "@playwright/test"
import { expect } from "@playwright/test"

export class SessionDetailsPage {
  readonly page: Page

  constructor(page: Page) {
    this.page = page
  }

  async checkAllValuesOnSessionDetailsPage() {
    expect(this.page.getByRole("tab", { name: "Session" })).toBeVisible()
    expect(this.page.getByRole("tab", { name: "Launcher Diagnostics" })).toBeVisible()
    expect(this.page.getByRole("heading", { name: "example1" })).toBeVisible()
    expect(this.page.getByText("Working directory")).toBeVisible()
    expect(this.page.getByText("R Version")).toBeVisible()
    expect(this.page.getByLabel("Session Details").getByText("Status")).toBeVisible()
    expect(this.page.getByLabel("Session Details").getByText("Created")).toBeVisible()
    expect(this.page.getByLabel("Session Details").getByText("Last used")).toBeVisible()
    expect(this.page.getByRole("button", { name: "Force quit" })).toBeEnabled()
  }
}
