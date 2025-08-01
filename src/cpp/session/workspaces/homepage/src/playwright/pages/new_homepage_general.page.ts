import type { Page, Locator } from "@playwright/test"

export class NewHomePageGeneral {
  readonly page: Page
  readonly current_user_dropdown: Locator
  readonly settings_gear_link: Locator
  readonly sign_out_link: Locator
  readonly projects_tab: Locator
  readonly jobs_tab: Locator
  readonly logo_link: Locator

  constructor(page: Page) {
    this.page = page
    this.current_user_dropdown = page.locator("button#current-user")
    this.settings_gear_link = page.locator("a[href='/settings']")
    this.sign_out_link = page.locator("form[action='/api/server/auth-sign-out']")
    this.projects_tab = page.getByRole("link", { name: "Projects", exact: true })
    this.jobs_tab = page.getByRole("link", { name: "Jobs", exact: true })
    this.logo_link = page.locator("//*[@id='posit-logo']/../..")
  }
}
