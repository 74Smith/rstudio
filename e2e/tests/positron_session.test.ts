import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { Positron } from '../pages/positron_session.page';
import { PositronActions } from '../actions/positron.actions';

test('Start and navigate to new Positron session @smoke @positron', async ({ page }) => {
  /**
   * Test the start new session functionality.
   */
  const sessionName = "Test Positron Session";
  const homepageActions = new HomepageActions(page);
  const positron = new Positron(page);
  const positronActions = new PositronActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  // Start a new Positron session
  await homepageActions.startNewSession({ sessionType: "Positron", autoJoin: false, sessionName });
  await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Starting" })).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Active" })).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("link", { name: sessionName })).toBeVisible({ timeout: 10_000 });
  await homepageActions.clickOnActiveSessionLinkFromHomepageBySessionName(sessionName);
  await positronActions.waitForPageToLoad();
});

test('Launch Positron Pro and verify correct initialization @positron', async ({ page }) => {
  /**
   * Test Positron Pro session launches correctly and all core components are visible.
   */
  test.setTimeout(180_000);
  const sessionName = "Test Positron Initialization";
  const homepageActions = new HomepageActions(page);
  const positron = new Positron(page);
  const positronActions = new PositronActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  // Start a new Positron session with autoJoin
  await homepageActions.startNewSession({ sessionType: 'Positron', autoJoin: true, sessionName });
  await page.waitForLoadState('domcontentloaded', { timeout: 30_000 });
  await positronActions.waitForPageToLoad();

  // Verify core Positron UI elements are visible
  await expect(positron.statusProblems).toBeVisible({ timeout: 10_000 });
  await expect(positron.positWorkbenchBtn).toBeVisible({ timeout: 10_000 });
  await expect(positron.sessionSelector).toBeVisible({ timeout: 10_000 });

  // Verify interpreter is loaded (R by default)
  await expect(positron.sessionSelector).toHaveAttribute('aria-label', 'Select Interpreter Session', { timeout: 30_000 });
  await expect(positron.sessionSelector).toContainText('R', { timeout: 10_000 });

  // Verify console is ready
  await expect(positron.consoleOutputR).toBeVisible({ timeout: 10_000 });
});
