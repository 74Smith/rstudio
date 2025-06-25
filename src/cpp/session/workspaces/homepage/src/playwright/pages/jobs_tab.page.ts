import type { Page, Locator } from "@playwright/test"
import { expect } from "@playwright/test"
import { GeneralLocatorsPage } from "./general_locators.page"

export class JobsTabPage {
  readonly page: Page
  readonly job_column_setting: Locator
  readonly gen_locators: GeneralLocatorsPage
  readonly job_page_rows: Locator

  constructor(page: Page) {
    this.page = page
    this.job_column_setting = page.getByRole("button", { name: "Column settings" })
    this.gen_locators = new GeneralLocatorsPage(this.page)
    this.job_page_rows = page.locator("#storybook-root tbody tr")
  }

  // job_page_rows.first().locator("svg")
  get_audited_job_icon_by_row_index(rowIndex: number): Locator {
    return this.job_page_rows.nth(rowIndex).locator("svg")
  }
  // Helpers
  async all_jobs_column_name_are_present(jobs_column_names: string[]) {
    for (const column_name of jobs_column_names) {
      await expect(this.gen_locators.cell_by_name(column_name)).toBeVisible()
    }
    await this.job_column_setting.click()
    for (const setting_column_name of jobs_column_names) {
      // check that all job column names are visible excpet Job name
      if (setting_column_name !== "Job Name") {
        await expect(this.gen_locators.dialog_by_text(setting_column_name)).toBeVisible()
      }
    }
    await this.job_column_setting.click()
  }
  async hide_jobs_column_check_visibility(columnName: string, columnNames: string[]) {
    await this.job_column_setting.click()
    // Uncheck the checkbox for the column
    const checkbox = this.gen_locators.checkbox_by_name(columnName)
    await checkbox.click()

    // Check that the column is not visible
    for (const name of columnNames) {
      if (name === columnName) {
        await expect(this.gen_locators.cell_by_name(name)).not.toBeVisible()
      } else {
        await expect(this.gen_locators.cell_by_name(name)).toBeVisible()
      }
    }
    // close the column settings dialog
    await checkbox.click()
    await this.job_column_setting.click()
  }
}
