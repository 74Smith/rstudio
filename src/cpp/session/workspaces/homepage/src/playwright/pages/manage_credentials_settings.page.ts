import type { Page, Locator } from "@playwright/test"
export class ManageCredentialsSettingsPage {
  readonly page: Page
  readonly databricks_workspace: Locator
  readonly snowflake_account: Locator
  readonly snowflake_posit_software_pbc: Locator
  readonly snowflake_posit_software_pbc_dev: Locator
  constructor(page: Page) {
    this.page = page
    this.databricks_workspace = page.locator("#rstudio_group_databricks_workspace")
    this.snowflake_account = page.locator("#rstudio_group_snowflake_account")
    this.snowflake_posit_software_pbc = page.locator("#Snowflake-POSIT_SOFTWARE_PBC")
    this.snowflake_posit_software_pbc_dev = page.locator("#Snowflake-POSIT_SOFTWARE_PBC_DEV")
  }
}
