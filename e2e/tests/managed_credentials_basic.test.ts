import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { Homepage } from '../pages/homepage.page';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';

/**
 * Basic Managed Credentials Tests
 *
 * Simple tests to verify managed credentials UI is accessible and functioning.
 * These tests don't require full Snowflake/Databricks configuration.
 */

test.describe('Managed Credentials - Basic', () => {

  test('Verify managed credentials in new session dialog @managedcredentials @smoke', async ({ page }) => {
    /**
     * Verify that managed credentials widgets appear in the new session dialog
     */
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);

    const user = await createUser();
    await performLogin(page, user.username, user.password);
    await homepageActions.waitForPageToLoad();

    // Start new session dialog
    await homepage.newSessionButton.click();
    await expect(homepage.newSessionDialog.title).toHaveText("New Session", { timeout: 10_000 });
    await homepage.newSessionDialog.ideTabByName("RStudio Pro").click();

    // Wait for credentials section to load
    await expect(page.getByText('Session Credentials')).toBeVisible({ timeout: 10_000 });

    // Verify at least one managed credentials provider is configured (Snowflake or Databricks)
    const hasSnowflake = await homepage.newSessionDialog.hasSnowflake();
    const hasDatabricks = await homepage.newSessionDialog.hasDatabricks();
    expect(hasSnowflake || hasDatabricks).toBeTruthy();

    // Close dialog
    await page.locator('button:has-text("Cancel")').click();
  });

  test('Verify managed credentials in homepage settings @managedcredentials @smoke', async ({ page }) => {
    /**
     * Verify Managed Credentials page in Settings has Databricks and Snowflake providers listed.
     */
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);

    const user = await createUser();
    await performLogin(page, user.username, user.password);
    await homepageActions.waitForPageToLoad();

    await homepageActions.navigateToHomepageSettings();
    await homepage.managedCredentialsBtnInSettings.click();
    expect(homepage.managedCredentialsPageHeader).toBeVisible({ timeout: 10_000 });
    expect(homepage.databricksHeader).toBeVisible({ timeout: 10_000 });
    expect(homepage.databricksWorkspace).toBeVisible({ timeout: 10_000 });
    expect(homepage.snowflakeHeader).toBeVisible({ timeout: 10_000 });
    expect(homepage.snowflakeRole1).toBeVisible({ timeout: 10_000 });
  });
});
