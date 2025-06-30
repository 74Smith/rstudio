import type { Page, Locator } from "@playwright/test"

export class GeneralSettingsPage {
  readonly page: Page
  readonly auto_join_session_toggle: Locator
  readonly notify_when_session_ready_toggle: Locator

  constructor(page: Page) {
    this.page = page
    this.auto_join_session_toggle = page.locator("#modal-auto-join-button")
    this.notify_when_session_ready_toggle = page.locator("#modal-notification-button")
  }
}
