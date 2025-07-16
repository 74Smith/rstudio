import type { Page, Locator } from "@playwright/test"
import { GeneralLocatorsPage } from "./general_locators.page"

export class ToastsPage {
  readonly page: Page
  readonly gen_locators: GeneralLocatorsPage
  readonly abnormal_exit_toast: Locator
  readonly one_abnormal_exit_description: Locator
  readonly details_button: Locator
  readonly dismiss_button: Locator
  readonly two_abnormal_exits_description: Locator

  constructor(page: Page) {
    this.page = page
    this.gen_locators = new GeneralLocatorsPage(page)
    this.abnormal_exit_toast = page.locator("//div[@data-title]")
    this.one_abnormal_exit_description = this.gen_locators.exact_text("1 Abnormal exit found")
    this.two_abnormal_exits_description = this.gen_locators.exact_text("2 Abnormal exits found")
    this.details_button = this.page.getByRole("button", { name: "Details" })
    this.dismiss_button = this.page.getByRole("button", { name: "Dismiss" })
  }
}
