import type { Page, Locator } from "@playwright/test"
export class LauncherDialogPage {
  readonly page: Page
  readonly start_session_button: Locator
  readonly cluster: Locator
  readonly join_session_when_ready_button: Locator
  readonly notify_when_session_is_ready_button: Locator

  constructor(page: Page) {
    this.page = page
    this.start_session_button = page.getByRole("button", { name: "New Session" })
    this.cluster = page.getByRole("combobox", { name: "Cluster" })
    this.join_session_when_ready_button = page.locator("#modal-auto-join-button")
    this.notify_when_session_is_ready_button = page.locator("#modal-notification-button")
  }
  ide_tab_by_name(ide_name: string): Locator {
    return this.page.getByRole("tab", { name: ide_name })
  }
  cluster_option(option: string): Locator {
    return this.page.getByRole("option", { name: option })
  }
  resource_profile_option(option: string): Locator {
    return this.page.getByRole("option", { name: option, exact: true })
  }
  async click_ide_tab_by_name(ide_name: string): Promise<void> {
    await this.ide_tab_by_name(ide_name).click()
  }
}
