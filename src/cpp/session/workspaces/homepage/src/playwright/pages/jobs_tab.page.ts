import type { Page, Locator } from "@playwright/test"
import { expect } from "@playwright/test"
import { GeneralLocatorsPage } from "./general_locators.page"

export class JobsTabPage {
  readonly page: Page
  readonly job_column_setting: Locator
  readonly gen_locators: GeneralLocatorsPage
  readonly job_page_rows: Locator
  readonly audited_job_icon: Locator
  readonly audited_job_info_card: Locator
  readonly audit_details_card: Locator
  readonly job_output_card: Locator
  readonly resource_usage_and_job_output_card: Locator
  readonly jobs_info_card_status_label: Locator
  readonly jobs_info_card_status_value: Locator
  readonly audited_details_job_content_body: Locator
  readonly jobs_output_panel: Locator
  readonly audit_details_card_content_body: Locator
  readonly audit_details_card_tabs_list: Locator
  readonly audit_details_card_tab_panel: Locator
  readonly audit_details_card_tabs_list_buttons: Locator
  readonly audit_details_digital_signature_tab_verified: Locator
  readonly audit_details_digital_signature_tab_algorithm: Locator
  readonly audit_details_digital_signature_tab_public_key_id: Locator
  readonly audit_details_digital_signature_tab_signature: Locator
  readonly audit_details_system_os: Locator
  readonly audit_details_system_kernel: Locator
  readonly audit_details_system_architecture: Locator
  readonly audit_details_system_locale: Locator
  readonly audit_details_py_env_version: Locator
  readonly audit_details_py_env_packages: Locator
  readonly audit_details_r_env_version: Locator
  readonly audit_details_r_env_blas: Locator
  readonly audit_details_r_env_lapack: Locator
  readonly audit_details_r_env_libraries: Locator
  readonly audit_details_download_button: Locator
  readonly audit_details_user_data: Locator
  readonly job_output_card_button_scroll: Locator
  readonly audited_job_info_submitted_date_time: Locator
  readonly retry_button: Locator

  constructor(page: Page) {
    this.page = page
    this.job_column_setting = page.getByRole("button", { name: "Column settings" })
    this.gen_locators = new GeneralLocatorsPage(this.page)
    this.job_page_rows = page.locator("#storybook-root tbody tr")
    this.audited_job_icon = page.locator("#audited")
    this.audited_job_info_card = page.locator("//h2[text()='sleep.R']/../..")
    this.audited_job_info_submitted_date_time = page.locator("//div[text()='Submitted'] /following-sibling::div")
    this.audited_details_job_content_body = page.locator("//h2[text()='sleep.R']/../following-sibling::div")
    this.audit_details_card = page.locator("//h2[text()='Audit Details']/..")
    this.audit_details_card_content_body = page.locator("//h2[text()='Audit Details']/..//div[@data-slot='tabs']")
    this.audit_details_card_tabs_list = page.locator("//h2[text()='Audit Details']/..//div[@role='tablist']")
    this.audit_details_card_tabs_list_buttons = page.locator(
      "//h2[text()='Audit Details']/..//div[@role='tablist']//button"
    )
    this.audit_details_card_tab_panel = page.locator("//h2[text()='Audit Details']/..//div[@role='tabpanel']")
    this.audit_details_digital_signature_tab_verified = page.locator("#audit-signature-verified")
    this.audit_details_digital_signature_tab_algorithm = page.locator("#audit-algo")
    this.audit_details_digital_signature_tab_public_key_id = page.locator("#audit-pubkey-id")
    this.audit_details_digital_signature_tab_signature = page.locator("#audit-signature-value")
    this.audit_details_system_os = page.locator("#sys-os")
    this.audit_details_system_kernel = page.locator("#sys-kernel")
    this.audit_details_system_architecture = page.locator("#sys-arch")
    this.audit_details_system_locale = page.locator("#sys-locale")
    this.audit_details_py_env_version = page.locator("#py-env-version")
    this.audit_details_py_env_packages = page.locator("#py-env-packages")
    this.audit_details_r_env_version = page.locator("#r-env-version")
    this.audit_details_r_env_blas = page.locator("#r-env-blas")
    this.audit_details_r_env_lapack = page.locator("#r-env-lapack")
    this.audit_details_r_env_libraries = page.locator("#r-env-libs")
    this.audit_details_download_button = page.locator("#download-audit-details")
    this.audit_details_user_data = page.locator("div[id^='audit-user-data-']")
    this.job_output_card = page.locator("//h2[text()='Job Output']/..")
    this.resource_usage_and_job_output_card = page.locator("//h2[text()='Resource Usage and Job Output']/..")
    this.jobs_info_card_status_label = page.locator("//div[contains(@class, 'status')]")
    this.jobs_info_card_status_value = page.locator("//div[text()='Status']/..//span")
    this.jobs_output_panel = page.locator("//*[@class='shadow-sm']")
    this.job_output_card_button_scroll = page.locator("[title='Scroll to bottom']")
    this.retry_button = page.getByTestId("retry-button")
  }

  fields_on_jobs_info_card(field: string) {
    return this.page.locator("//h2[text()='sleep.R']/../..//*[text()='" + field + "']")
  }

  fields_on_resource_usage_and_job_output_card(field: string) {
    return this.page.locator("//h2[text()='Resource Usage and Job Output']/../..//*[text()='" + field + "']")
  }
  // Helpers
  async jobs_info_status_check(jobs_status: string, options?: { timeout?: number }) {
    await expect(this.jobs_info_card_status_label).toHaveText(jobs_status, options)
  }

  async all_jobs_column_name_are_present(jobs_column_names: string[]) {
    for (const column_name of jobs_column_names) {
      await expect(this.gen_locators.cell_by_name(column_name)).toBeVisible()
    }
    await this.job_column_setting.click()
    for (const setting_column_name of jobs_column_names) {
      // check that all job column names are visible excpet Job name
      if (setting_column_name !== "Name") {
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

  async check_all_fields_are_present_on_jobs_info_card() {
    const jobs_info_fields = ["Cluster", "Status", "Submitted", "Working directory", "Arguments", "Tags"]
    const jobs_info_values = [
      "Local",
      "/home/brice/example",
      "--arg1",
      "value1",
      "--arg2",
      "value2",
      "rstudio-r-script-job:~/sleep.R",
      "pwb-audited-job:false",
      "pwb-audited-job:true"
    ]
    for (const field of jobs_info_fields) {
      await expect(this.fields_on_jobs_info_card(field)).toBeVisible()
    }
    for (const value of jobs_info_values) {
      await expect(this.fields_on_jobs_info_card(value)).toBeVisible()
    }
    await expect(this.audited_job_info_submitted_date_time).toHaveText(
      /^\d{1,2}\/\d{1,2}\/\d{4}, \d{1,2}:\d{2}:\d{2} (AM|PM)/
    )
    await expect(this.jobs_info_card_status_label).toBeVisible()
  }
  async check_all_fields_are_present_on_audit_details_card() {
    await expect(this.audit_details_card).toBeVisible()
    await expect(this.audit_details_card_content_body).toBeVisible()
    await expect(this.audit_details_card_tabs_list).toBeVisible()
    await expect(this.audit_details_card_tabs_list_buttons).toHaveCount(5)
    await expect(this.audit_details_download_button).toBeVisible()
    await expect(this.audit_details_download_button).toBeEnabled()
    const audit_details_tabs_names = [
      "Digital Signature",
      "System",
      "Python Environment",
      "R Environment",
      "User-defined Data"
    ]
    for (let i = 0; i < audit_details_tabs_names.length; i++) {
      const tabName = audit_details_tabs_names[i]
      const button = this.audit_details_card_tabs_list_buttons.nth(i)

      await expect(button).toHaveText(tabName)
      await button.click()
      await this.audit_details_card_content_body.waitFor({ state: "visible" })

      if (tabName === "Digital Signature") {
        await expect(this.audit_details_digital_signature_tab_verified).toBeVisible()
        await expect(this.audit_details_digital_signature_tab_algorithm).toBeVisible()
        await expect(this.audit_details_digital_signature_tab_public_key_id).toBeVisible()
        await expect(this.audit_details_digital_signature_tab_signature).toBeVisible()
      } else if (tabName === "System") {
        await expect(this.audit_details_system_os).toBeVisible()
        await expect(this.audit_details_system_kernel).toBeVisible()
        await expect(this.audit_details_system_architecture).toBeVisible()
        await expect(this.audit_details_system_locale).toBeVisible()
      } else if (tabName === "Python Environment") {
        await expect(this.audit_details_py_env_version).toBeVisible()
        await expect(this.audit_details_py_env_packages).toBeVisible()
      } else if (tabName === "R Environment") {
        await expect(this.audit_details_r_env_version).toBeVisible()
        await expect(this.audit_details_r_env_blas).toBeVisible()
        await expect(this.audit_details_r_env_lapack).toBeVisible()
        await expect(this.audit_details_r_env_libraries).toBeVisible()
      } else if (tabName === "User-defined Data") {
        await expect(this.audit_details_user_data).toHaveCount(2)
      }
    }
  }
  async check_all_fields_are_present_on_job_output_card() {
    await expect(this.job_output_card).toBeVisible()
    await expect(this.jobs_output_panel).toBeVisible()
    await expect(this.job_output_card_button_scroll).toBeVisible()
  }
  async check_all_fields_are_present_on_resource_usage_and_job_output_card() {
    const resource_usage_and_job_output_fields = ["CPU", "Memory(res)", "Memory(virt)"]
    for (const field of resource_usage_and_job_output_fields) {
      await expect(this.fields_on_resource_usage_and_job_output_card(field)).toBeVisible()
    }
    await expect(this.jobs_output_panel).toBeVisible()
  }
}
