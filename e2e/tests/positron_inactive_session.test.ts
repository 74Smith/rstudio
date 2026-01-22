import { test, expect } from '@playwright/test';
import { Positron } from '../pages/positron_session.page';
import { PositronActions } from '../actions/positron.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { performLogin } from '../actions/login.actions';
import { createUser } from '../actions/userCreation';
import { LoginPage } from '../pages/login.page';

test.describe('Positron Inactive Session Tests', () => {
  test.beforeEach(async ({ page }) => {
    test.setTimeout(240_000);

    const user = await createUser();
    await performLogin(page, user.username, user.password, true);

    const homepageActions = new HomepageActions(page);
    const positronActions = new PositronActions(page);

    await homepageActions.tryQuitAllSessions();
    await homepageActions.startNewSession({ sessionType: 'Positron' });
    await positronActions.waitForPageToLoad();
  });

  test('Inactive session dialog after logout @positron', async ({ page, context }) => {
    /**
     * Positron sessions should not remain active after logging out of RSW
     */
    const positron = new Positron(page);
    const positronActions = new PositronActions(page);

    // Sign out in new tab, then return to Positron tab
    await positronActions.signoutInNewTab(context);

    // Verify the inactive session popup appears on the Positron tab
    await positronActions.verifySessionPopupVisible('Posit Workbench Login Required', 'Login');

    // Click the dialog action button (opens login in new tab)
    await positron.sessionDialogActionButton.click();

    // Verify that the Positron session is locked and cannot open files/folders
    await positronActions.verifyCannotOpenFile();
    await positronActions.verifyCannotOpenFolder();

    // Switch to the login tab and verify signin button is visible
    const pages = context.pages();
    await pages[1].bringToFront();
    const loginPage = new LoginPage(pages[1]);
    await expect(loginPage.signinButton).toBeVisible({ timeout: 10_000 });
  });

  test('Inactive session dialog after quit @positron', async ({ page, context }) => {
    /**
     * Positron sessions should show inactive session dialog after the session is quit from homepage
     */
    const positron = new Positron(page);
    const positronActions = new PositronActions(page);
    const homepageActions = new HomepageActions(page);

    await positronActions.quitSessionsInNewTab(context);
    await positronActions.verifySessionPopupVisible('Posit Workbench Session Exited', 'Return to Posit Workbench');

    await positron.sessionDialogActionButton.click();
    const isHomepageVisible = await homepageActions.isRStudioHomepageVisible(10_000);
    expect(isHomepageVisible).toBe(true);
  });
});
