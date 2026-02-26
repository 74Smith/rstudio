import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { Homepage } from '../pages/homepage.page';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { IDEActions } from '../actions/ide_base.actions';

/**
 * Snowflake OAuth E2E Test
 *
 * Prerequisites:
 * - Snowflake OAuth configured (via setup-snowflake.sh)
 * - rserver.conf has allow-refresh-snowflake-roles=1
 *
 * Credentials:
 * - Automatically loaded from 1Password (CI) or .env file (local)
 * - SNOWFLAKE_USERNAME: SVC_WORKBENCH_TEST_USER
 * - SNOWFLAKE_PASSWORD: From 1Password vault
 */

test.describe('RStudio Snowflake OAuth', () => {

  test('Snowflake OAuth login flow @managedcredentials @snowflake', async ({ page, context }) => {
    /**
     * Test Snowflake OAuth end-to-end flow:
     * 1. Open new session dialog
     * 2. Click Snowflake sign in button
     * 3. Handle OAuth in new tab (enter credentials)
     * 4. Return to session dialog
     * 5. Verify signed in status
     * 6. Start session
     */

    const sessionName = 'RStudio Snowflake OAuth Test';
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);
    const ideActions = new IDEActions(page);

    // Get test credentials from environment variables
    // Loaded automatically from 1Password (CI) or .env file (local)
    const snowflakeUsername = process.env.SNOWFLAKE_USERNAME;
    const snowflakePassword = process.env.SNOWFLAKE_PASSWORD;

    if (!snowflakeUsername || !snowflakePassword) {
      throw new Error('SNOWFLAKE_USERNAME and SNOWFLAKE_PASSWORD environment variables must be set');
    }

    // Create user and login to Workbench
    const user = await createUser();
    await performLogin(page, user.username, user.password);
    await homepageActions.waitForPageToLoad();

    // Open new session dialog
    await homepage.newSessionButton.click();
    await expect(homepage.newSessionDialog.title).toHaveText("New Session", { timeout: 10_000 });

    // Select RStudio Pro
    await homepage.newSessionDialog.ideTabByName("RStudio Pro").click();
    await homepage.newSessionDialog.sessionNameInput.fill(sessionName);

    // Wait for Session Credentials section to appear
    await expect(page.getByText('Session Credentials')).toBeVisible({ timeout: 10_000 });
    console.log('✅ Session Credentials section visible');

    // Click on Snowflake credential widget button - this will open OAuth in new tab
    const [oauthPage] = await Promise.all([
      context.waitForEvent('page'),  // Wait for new tab to open
      homepage.snowflakeWidgetButton.click()
    ]);

    console.log('✅ OAuth page opened:', oauthPage.url());

    // Now working in the new tab (oauthPage) - wait for Snowflake login page to load
    await oauthPage.waitForLoadState('networkidle');

    // Enter Snowflake credentials
    await oauthPage.fill('[autocomplete="username"]', snowflakeUsername);
    await oauthPage.fill('[autocomplete="current-password"]', snowflakePassword);

    // Click sign in button
    const signInButton = oauthPage.getByRole('button', { name: 'Sign In' }).nth(1);
    await expect(signInButton).toBeVisible({ timeout: 10_000 });
    await signInButton.click();

    // Check for "Allow" authorization button (may appear on first OAuth flow)
    const allowButton = oauthPage.getByRole('button', { name: 'Allow' });
    try {
      await allowButton.waitFor({ timeout: 5_000 });
      await allowButton.click();
      console.log('✅ Clicked "Allow" authorization button');
    } catch (e) {
      console.log('ℹ️ No "Allow" button found, proceeding...');
    }

    // OAuth tab will automatically close after successful redirect
    // Wait a moment for the redirect to complete
    await page.waitForTimeout(2000);
    console.log('✅ OAuth flow completed, returned to main page');

    // Back on main page - verify signed in status
    const toEnableSnowflakeWidgetBtn = page.locator("[aria-label='Snowflake Credential Selection - Disabled']");
    await expect(toEnableSnowflakeWidgetBtn).toBeVisible({ timeout: 30_000 });
    await toEnableSnowflakeWidgetBtn.click();
    const enabledSnowflakeWidgetBtn = page.locator("[aria-label='Snowflake Credential Selection - Enabled']");
    await expect(enabledSnowflakeWidgetBtn).toBeVisible({ timeout: 10_000 });

    // Launch the session
    await homepage.newSessionDialog.launchButton.click();
    await ideActions.waitForPageToLoad();
  });
});
