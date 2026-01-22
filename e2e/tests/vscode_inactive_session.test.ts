import { test, expect } from '@playwright/test';
import { VSCode } from '../pages/vscode_session.page';
import { VSCodeActions } from '../actions/vscode.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { performLogin } from '../actions/login.actions';
import { createUser } from '../actions/userCreation';
import { LoginPage } from '../pages/login.page';

test.describe('VSCode Inactive Session Tests', () => {
  test.beforeEach(async ({ page }) => {
    test.setTimeout(240_000);

    const user = await createUser();
    await performLogin(page, user.username, user.password, true);

    const homepageActions = new HomepageActions(page);
    const vscodeActions = new VSCodeActions(page);

    await homepageActions.tryQuitAllSessions();
    await homepageActions.startNewSession({ sessionType: 'VS Code' });
    await vscodeActions.waitForPageToLoad();
  });

  test('Inactive session dialog after logout @vscode', async ({ page, context }) => {
    /**
     * VS Code sessions should not remain active after logging out of RSW
     */
    const vscode = new VSCode(page);
    const vscodeActions = new VSCodeActions(page);

    // Sign out in new tab, then return to VSCode tab
    await vscodeActions.signoutInNewTab(context);

    // Verify the inactive session popup appears on the VSCode tab
    await vscodeActions.verifySessionPopupVisible('Posit Workbench Login Required', 'Login');

    // Click the dialog action button (opens login in new tab)
    await vscode.sessionDialogActionButton.click();

    // Verify that the VSCode session is locked and cannot open files/folders
    await vscodeActions.verifyCannotOpenFile();
    await vscodeActions.verifyCannotOpenFolder();

    // Switch to the login tab and verify signin button is visible
    const pages = context.pages();
    await pages[1].bringToFront();
    const loginPage = new LoginPage(pages[1]);
    await expect(loginPage.signinButton).toBeVisible({ timeout: 10_000 });
  });

  test('Inactive session dialog after quit @vscode', async ({ page, context }) => {
    /**
     * VS Code sessions should show inactive session dialog after the session is quit from homepage
     */
    const vscode = new VSCode(page);
    const vscodeActions = new VSCodeActions(page);
    const homepageActions = new HomepageActions(page);

    await vscodeActions.quitSessionsInNewTab(context);
    await vscodeActions.verifySessionPopupVisible('Posit Workbench Session Exited', 'Return to Posit Workbench');

    await vscode.sessionDialogActionButton.click();
    const isHomepageVisible = await homepageActions.isRStudioHomepageVisible(10_000);
    expect(isHomepageVisible).toBe(true);
  });
});
