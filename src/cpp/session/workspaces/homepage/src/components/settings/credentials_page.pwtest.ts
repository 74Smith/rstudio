import { test, expect } from "@playwright/test"
import { GeneralLocatorsPage } from "../../playwright/pages/general_locators.page"
import { ManageCredentialsSettingsPage } from "../../playwright/pages/manage_credentials_settings.page"

test.skip("Managed Credentials Settings", async ({ page }) => {
  const generalLocators = new GeneralLocatorsPage(page)
  const manageCredentialsSettings = new ManageCredentialsSettingsPage(page)
  await page.goto("/iframe.html?path=/story/settings-credentials-page--default")
  await expect(generalLocators.h2_exact_text("Managed Credentials")).toBeVisible()
  await expect(generalLocators.h3_exact_text("Databricks")).toBeVisible()
  await expect(generalLocators.h3_exact_text("Snowflake")).toBeVisible()
  await expect(manageCredentialsSettings.databricks_workspace).toBeVisible()
  await expect(manageCredentialsSettings.snowflake_account).toBeVisible()
  await expect(generalLocators.button_by_name("Collapse Databricks controls")).toHaveAttribute("data-state", "open")
  await expect(
    generalLocators.exact_text("Main (https://rstudio-partner-posit-default.cloud.databricks.com)")
  ).toBeVisible()
  await expect(generalLocators.exact_text("Example (https://my-databricks-instance.com)")).toBeVisible()
  await generalLocators.button_by_name("Collapse Databricks controls").click()
  await expect(generalLocators.button_by_name("Expand Databricks controls")).toHaveAttribute("data-state", "closed")

  await expect(generalLocators.button_by_name("Collapse Snowflake controls")).toHaveAttribute("data-state", "open")
  await expect(generalLocators.h4_exact_text("POSIT_SOFTWARE_PBC")).toBeVisible()
  await expect(generalLocators.button_by_name("Collapse POSIT_SOFTWARE_PBC controls")).toHaveAttribute(
    "data-state",
    "open"
  )
  await expect(manageCredentialsSettings.snowflake_posit_software_pbc.getByText("Default Role")).toBeVisible()
  await expect(manageCredentialsSettings.snowflake_posit_software_pbc.getByText("DEVELOPER")).toBeVisible()
  await expect(manageCredentialsSettings.snowflake_posit_software_pbc.getByText("ROLE", { exact: true })).toBeVisible()
  await expect(
    manageCredentialsSettings.snowflake_posit_software_pbc.getByRole("textbox", { name: "Role Name (Optional)" })
  ).toBeVisible()
  await generalLocators.button_by_name("Collapse POSIT_SOFTWARE_PBC controls").click()
  await expect(generalLocators.button_by_name("Expand POSIT_SOFTWARE_PBC")).toHaveAttribute("data-state", "closed")

  await expect(
    manageCredentialsSettings.snowflake_posit_software_pbc_dev.getByText("Default Role", { exact: true })
  ).toBeVisible()
  await expect(
    manageCredentialsSettings.snowflake_posit_software_pbc_dev.getByText('"APP GROUP - SNOWFLAKE-DEV - DEVELOPER"')
  ).toBeVisible()
  await expect(
    manageCredentialsSettings.snowflake_posit_software_pbc_dev.getByText("DEVELOPER", { exact: true })
  ).toBeVisible()
  await expect(
    manageCredentialsSettings.snowflake_posit_software_pbc_dev.getByText("ROLE", { exact: true })
  ).toBeVisible()
  await expect(
    manageCredentialsSettings.snowflake_posit_software_pbc_dev.getByRole("textbox", { name: "Role Name (Optional)" })
  ).toBeVisible()
  await generalLocators.button_by_name("Collapse POSIT_SOFTWARE_PBC_DEV controls").click()
  await expect(generalLocators.button_by_name("Expand POSIT_SOFTWARE_PBC_DEV controls")).toHaveAttribute(
    "data-state",
    "closed"
  )
})

test("Managed Credentials Settings - No Credentials", async ({ page }) => {
  const generalLocators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/settings-credentials-page--no-creds")
  await expect(generalLocators.h2_exact_text("Managed Credentials")).toBeVisible()
  await expect(generalLocators.h3_exact_text("Databricks")).toBeVisible()
  await expect(generalLocators.h3_exact_text("Snowflake")).toBeVisible()
  await expect(generalLocators.exact_text("No Databricks instances available")).toBeVisible()
  await expect(generalLocators.exact_text("No Snowflake roles or accounts available")).toBeVisible()
})
