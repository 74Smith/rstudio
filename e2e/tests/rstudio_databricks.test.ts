import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { Homepage } from '../pages/homepage.page';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { IDEActions } from '../actions/ide_base.actions';
import { generateTOTP } from '../utils/totp';

/**
 * Databricks Managed Credentials Tests for RStudio
 *
 * Prerequisites:
 * - Databricks OAuth configured (via databricks.conf)
 * - Service account credentials from 1Password (via CI) or .env file (local dev)
 *
 * Required environment variables:
 * - DATABRICKS_SERVICE_ACCOUNT_EMAIL: Service account email (rstudio-ide-test@posit.co)
 * - DATABRICKS_SERVICE_ACCOUNT_PASSWORD: Service account password
 * - DATABRICKS_SERVICE_ACCOUNT_OTP_SECRET: TOTP secret for 2FA
 *
 * OAuth Flow:
 * 1. Workbench → Databricks OAuth → Okta SSO
 * 2. Enter service account credentials
 * 3. Generate and enter TOTP code for 2FA
 * 4. Redirect back to Workbench with OAuth token
 */

test.describe('RStudio Databricks Managed Credentials', () => {
  test('Databricks OAuth with Okta SSO @managedcredentials @databricks', async ({ page, context }) => {
    /**
     * Test Databricks OAuth flow with Okta SSO authentication.
     *
     * Flow:
     * 1. Open new session dialog
     * 2. Click Databricks sign in → Opens OAuth in new tab
     * 3. Databricks redirects to Okta SSO
     * 4. Enter service account credentials
     * 5. Generate and enter TOTP code for 2FA
     * 6. Okta redirects back to Databricks, then back to Workbench
     * 7. Verify signed in and launch session
     */

    const sessionName = 'RStudio Databricks OAuth';
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);
    const ideActions = new IDEActions(page);

    // Get service account credentials from environment
    const serviceAccountEmail = process.env.DATABRICKS_SERVICE_ACCOUNT_EMAIL;
    const serviceAccountPassword = process.env.DATABRICKS_SERVICE_ACCOUNT_PASSWORD;
    const otpSecret = process.env.DATABRICKS_SERVICE_ACCOUNT_OTP_SECRET;

    if (!serviceAccountEmail || !serviceAccountPassword || !otpSecret) {
      throw new Error(
        'Missing required environment variables: DATABRICKS_SERVICE_ACCOUNT_EMAIL, ' +
        'DATABRICKS_SERVICE_ACCOUNT_PASSWORD, DATABRICKS_SERVICE_ACCOUNT_OTP_SECRET'
      );
    }

    console.log(`Using service account: ${serviceAccountEmail}`);

    await test.step('Login to Workbench', async () => {
      const user = await createUser();
      await performLogin(page, user.username, user.password);
      await homepageActions.waitForPageToLoad();
    });

    let oauthPage: any;
    await test.step('Open new session dialog with Databricks credentials', async () => {
      await homepage.newSessionButton.click();
      await expect(homepage.newSessionDialog.title).toHaveText("New Session", { timeout: 10_000 });
      await homepage.newSessionDialog.ideTabByName("RStudio Pro").click();
      await homepage.newSessionDialog.sessionNameInput.fill(sessionName);
      await expect(page.getByText('Session Credentials')).toBeVisible({ timeout: 10_000 });

      // Click Databricks sign in - opens OAuth in new tab
      [oauthPage] = await Promise.all([
        context.waitForEvent('page'),
        page.locator('[aria-label*="Databricks"]').first().click(),
      ]);
      console.log('OAuth page opened:', oauthPage.url());
    });

    await test.step('Navigate to Okta SSO via Databricks', async () => {
      await oauthPage.waitForURL(/cloud\.databricks\.com\/login\.html/, { timeout: 15_000 });

      const ssoButton = oauthPage.locator('a:has-text("Continue with SSO")');
      await expect(ssoButton).toBeVisible({ timeout: 10_000 });
      await ssoButton.click();

      await oauthPage.waitForURL(/okta\.com/, { timeout: 15_000 });
      console.log('Redirected to Okta SSO:', oauthPage.url());
    });

    await test.step('Enter Okta credentials', async () => {
      const usernameField = oauthPage.locator('#input28');
      const passwordField = oauthPage.locator('input[type="password"]');
      const nextButton = oauthPage.locator('input[value="Next"]');
      const verifyButton = oauthPage.locator("input[value='Verify']");

      await expect(usernameField).toBeVisible({ timeout: 10_000 });
      await usernameField.fill(serviceAccountEmail);

      await expect(nextButton).toBeVisible({ timeout: 10_000 });
      await nextButton.click();

      await expect(passwordField).toBeVisible({ timeout: 5_000 });
      await passwordField.fill(serviceAccountPassword);

      await expect(verifyButton).toBeVisible({ timeout: 10_000 });
      await verifyButton.click();
    });

    await test.step('Complete 2FA authentication', async () => {
      await oauthPage.waitForLoadState('networkidle', { timeout: 10_000 });

      const otpField = oauthPage.locator('input[type="text"], input[type="tel"], input[autocomplete="one-time-code"]').first();
      await expect(otpField).toBeVisible({ timeout: 15_000 });

      const totpCode = generateTOTP(otpSecret);
      console.log('Generated TOTP code');
      await otpField.fill(totpCode);

      const verifyOtpButton = oauthPage.locator('button:has-text("Verify"), input[value="Verify"]');
      await expect(verifyOtpButton).toBeVisible({ timeout: 10_000 });
      await verifyOtpButton.click();
    });

    await test.step('Wait for OAuth redirect to Workbench', async () => {
      try {
        await oauthPage.waitForURL(/oauth_redirect_callback|localhost:8787/, { timeout: 15_000 });
        console.log('OAuth redirected to callback URL');
        await oauthPage.waitForTimeout(2000);
        await oauthPage.close();
      } catch (e) {
        console.log('OAuth page closed or timed out (this may be expected)');
      }
    });

    await test.step('Verify credentials and launch RStudio session', async () => {
      const databricksWidgetEnabled = page.locator('[aria-label*="Databricks"][aria-label*="Enabled"]');
      await expect(databricksWidgetEnabled).toBeVisible({ timeout: 30_000 });

      await homepage.newSessionDialog.launchButton.click();
      await ideActions.waitForPageToLoad();
    });
  });
});
