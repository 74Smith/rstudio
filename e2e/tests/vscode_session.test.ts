import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { performLogin } from '../actions/login.actions';
import {HomepageActions} from '../actions/homepage.actions';
import { VSCode } from '../pages/vscode_session.page';
import { VSCodeActions } from '../actions/vscode.actions';

test('Start and navigate to new VS Code session @smoke @vscode', async ({ page }) => {
  /**
   * Test the start new session functionality.
   */
  const sessionName = "Test VS Code Session";
  const homepageActions = new HomepageActions(page);
  const vscode = new VSCode(page);
  const vscodeActions = new VSCodeActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  // Start a new VS Code session
  await homepageActions.startNewSession({ sessionType: "VS Code", autoJoin: false, sessionName });
  await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Starting" })).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Active" })).toBeVisible({ timeout: 60_000 });
  await expect(page.getByRole("link", { name: sessionName })).toBeVisible({ timeout: 10_000 });
  await homepageActions.clickOnActiveSessionLinkFromHomepageBySessionName(sessionName);
  await vscodeActions.waitForPageToLoad();
});
