import type { Page, Locator } from "@playwright/test"
export class LauncherDialogPage {
  readonly page: Page
  readonly session_name_input: Locator
  readonly start_session_button: Locator
  readonly cluster: Locator
  readonly join_session_when_ready_button: Locator
  readonly notify_when_session_is_ready_button: Locator
  readonly pop_up_message: Locator
  readonly launch_session_button: Locator

  constructor(page: Page) {
    this.page = page
    this.session_name_input = page.locator("[role='dialog'] #rstudio_label_session_name")
    this.start_session_button = page.getByRole("button", { name: "New Session" })
    this.cluster = page.getByRole("combobox", { name: "Cluster" })
    this.join_session_when_ready_button = page.locator("#modal-auto-join-button")
    this.notify_when_session_is_ready_button = page.locator("#modal-notification-button")
    this.pop_up_message = page.locator("[data-radix-popper-content-wrapper]")
    this.launch_session_button = page.getByRole("button", { name: "Launch" })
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
