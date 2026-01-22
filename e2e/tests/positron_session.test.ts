import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { PositronActions } from '../actions/positron.actions';

test.describe('Positron session creation tests', () => {
  test.beforeEach(async ({ page }) => {
    const user = await createUser();
    await performLogin(page, user.username, user.password);
  });

  test('Start and navigate to new Positron session @smoke @positron', async ({ page }) => {
    const sessionName = "Test Positron Session";
    const homepageActions = new HomepageActions(page);
    const positronActions = new PositronActions(page);

    await homepageActions.startNewSession({ sessionType: "Positron", autoJoin: false, sessionName });
    await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole("button", { name: "Starting" })).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole("button", { name: "Active" })).toBeVisible({ timeout: 60_000 });
    await expect(page.getByRole("link", { name: sessionName })).toBeVisible({ timeout: 10_000 });
    await homepageActions.clickOnActiveSessionLinkFromHomepageBySessionName(sessionName);
    await positronActions.waitForPageToLoad();
  });

  test('Quit Positron session @positron', async ({ page }) => {
    const homepageActions = new HomepageActions(page);
    const positronActions = new PositronActions(page);

    await positronActions.createPositronSession(false, 'Positron Session');
    await expect(homepageActions.homepage.sessionByNameText('Positron Session')).toBeVisible();
    await homepageActions.clickOnSessionCheckbox('Positron Session');
    await homepageActions.homepage.quitButton.click();
    await expect(homepageActions.homepage.noProjects).toBeVisible({ timeout: 10_000 });
  });

  test('Force quit Positron session @positron', async ({ page }) => {
    const homepageActions = new HomepageActions(page);
    const positronActions = new PositronActions(page);

    await positronActions.createPositronSession(false, 'Positron Session');
    await expect(homepageActions.homepage.sessionByNameText('Positron Session')).toBeVisible();
    await homepageActions.homepage.sessionDetailsBtnBySessionName('Positron Session').click();
    await expect(homepageActions.homepage.sessionDetailsDialogHeader).toContainText('Session Details', { timeout: 40_000 });
    await expect(homepageActions.homepage.forceQuit).toBeVisible();
    await homepageActions.homepage.forceQuit.click();
    await homepageActions.homepage.confirmForceQuit.click();
    await expect(homepageActions.homepage.noProjects).toBeVisible({ timeout: 30_000 });
  });

  test('Rename Positron session @positron', async ({ page }) => {
    const homepageActions = new HomepageActions(page);
    const positronActions = new PositronActions(page);
    const originalSessionName = 'Positron Session';
    const renamedSessionName = 'Renamed PS';

    await positronActions.createPositronSession(false, originalSessionName);
    await expect(homepageActions.homepage.sessionByNameLink(originalSessionName)).toBeVisible();
    await homepageActions.homepage.sessionByNameText(originalSessionName).hover();
    await expect(homepageActions.homepage.sessionNameEditBtn(originalSessionName)).toBeVisible({ timeout: 40_000 });
    await homepageActions.homepage.sessionNameEditBtn(originalSessionName).click();

    await expect(homepageActions.homepage.editSessionNameField).toBeVisible({ timeout: 10_000 });
    await homepageActions.homepage.editSessionNameField.press('Control+a');
    await homepageActions.homepage.editSessionNameField.press('Delete');
    await homepageActions.homepage.editSessionNameField.fill(renamedSessionName);
    await homepageActions.homepage.editSessionNameField.press('Enter');
    await expect(homepageActions.homepage.sessionByNameLink(originalSessionName)).not.toBeVisible();
    await expect(homepageActions.homepage.sessionByNameLink(renamedSessionName)).toBeVisible();
  });
});
