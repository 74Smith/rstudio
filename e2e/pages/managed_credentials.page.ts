import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';

/**
 * Page object for Workbench Managed Credentials functionality
 */
export class ManagedCredentials extends PageObject {
  // Snowflake credential widgets
  public snowflakeCredentialWidget: Locator;
  public snowflakeAccountDropdown: Locator;
  public snowflakeRoleDropdown: Locator;
  public snowflakeAddRoleBtn: Locator;
  public snowflakeRoleInput: Locator;
  public snowflakeSignInBtn: Locator;
  public snowflakeRefreshRolesBtn: Locator;
  public snowflakeRolesList: Locator;

  // Databricks credential widgets
  public databricksCredentialWidget: Locator;
  public databricksCredentialWidgetBtnNotSignedIn: Locator;
  public databricksWorkspaceDropdown: Locator;
  public databricksSignInBtn: Locator;

  // Databricks OAuth page elements (on OAuth login page)
  public databricksEmailInput: Locator;
  public databricksPasswordInput: Locator;
  public databricksContinueButton: Locator;
  public databricksForgotPasswordLink: Locator;
  public databricksLogo: Locator;

  // Custom OAuth widgets
  public customOAuthWidget: Locator;
  public customOAuthSignInBtn: Locator;

  // Common elements
  public credentialStatus: Locator;
  public signOutBtn: Locator;
  public closeBtn: Locator;

  constructor(page: Page) {
    super(page);

    // Snowflake elements
    this.snowflakeCredentialWidget = page.locator('[class*="snowflake-credential-widget"]');
    this.snowflakeAccountDropdown = page.locator('[id*="snowflake-account-select"]');
    this.snowflakeRoleDropdown = page.locator('[id*="snowflake-role-select"]');
    this.snowflakeAddRoleBtn = page.locator('button:has-text("Add Role")');
    this.snowflakeRoleInput = page.locator('input[placeholder*="role" i]');
    this.snowflakeSignInBtn = page.locator('button:has-text("Sign In with Snowflake")');
    this.snowflakeRefreshRolesBtn = page.locator('button:has-text("Refresh Roles")');
    this.snowflakeRolesList = page.locator('[class*="snowflake-roles-list"]');

    // Databricks elements
    this.databricksCredentialWidget = page.locator('[class*="databricks-credential-widget"]');
    this.databricksCredentialWidgetBtnNotSignedIn = page.locator('[aria-label ="Databricks Credential Selection - Not signed in"]')
    this.databricksWorkspaceDropdown = page.locator('[id*="databricks-workspace-select"]');
    this.databricksSignInBtn = page.locator('button:has-text("Sign In with Databricks")');

    // Databricks OAuth page elements
    this.databricksEmailInput = page.locator('[data-testid="email-input"]');
    this.databricksPasswordInput = page.locator('[data-testid="password-input"]');
    this.databricksContinueButton = page.locator('[data-component-id*="ContinueButton"]');
    this.databricksForgotPasswordLink = page.locator('a[data-testid="forgot-password-link"]');
    this.databricksLogo = page.locator('img[alt="Databricks logo"]');

    // Custom OAuth elements
    this.customOAuthWidget = page.locator('[class*="oauth-credential-widget"]');
    this.customOAuthSignInBtn = page.locator('button:has-text("Sign In")');

    // Common elements
    this.credentialStatus = page.locator('[class*="credential-status"]');
    this.signOutBtn = page.locator('button:has-text("Sign Out")');
    this.closeBtn = page.locator('button:has-text("Close")');
  }

  /**
   * Select a Snowflake account from the dropdown
   */
  async selectSnowflakeAccount(accountName: string): Promise<void> {
    await this.snowflakeAccountDropdown.click();
    await this.page.locator(`option:has-text("${accountName}")`).click();
  }

  /**
   * Add a Snowflake role by typing the role name
   */
  async addSnowflakeRole(roleName: string): Promise<void> {
    await this.snowflakeAddRoleBtn.click();
    await this.snowflakeRoleInput.fill(roleName);
    await this.snowflakeSignInBtn.click();
  }

  /**
   * Get the currently selected Snowflake role text
   */
  async getSelectedSnowflakeRole(): Promise<string> {
    return await this.snowflakeRoleDropdown.textContent() || '';
  }

  /**
   * Select a Databricks workspace from the dropdown
   */
  async selectDatabricksWorkspace(workspaceName: string): Promise<void> {
    await this.databricksWorkspaceDropdown.click();
    await this.page.locator(`option:has-text("${workspaceName}")`).click();
  }
}
