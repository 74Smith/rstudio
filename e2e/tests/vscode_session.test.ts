import { test, expect } from '@playwright/test';
import { VSCodeActions } from '../actions/vscode.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { performLogin } from '../actions/login.actions';
import { createUser } from '../actions/userCreation';

test.describe('VSCode session sreation tests', () => {
  test.beforeEach(async ({ page }) => {
    const user = await createUser();
    await performLogin(page, user.username, user.password);
  });

  test('Start and navigate to new VS Code session @smoke @vscode', async ({ page }) => {
    const sessionName = "Test VS Code Session";
    const homepageActions = new HomepageActions(page);
    const vscodeActions = new VSCodeActions(page);

    await homepageActions.startNewSession({ sessionType: "VS Code", autoJoin: false, sessionName });
    await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole("button", { name: "Starting" })).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole("button", { name: "Active" })).toBeVisible({ timeout: 60_000 });
    await expect(page.getByRole("link", { name: sessionName })).toBeVisible({ timeout: 10_000 });
    await homepageActions.clickOnActiveSessionLinkFromHomepageBySessionName(sessionName);
    await vscodeActions.waitForPageToLoad();
});

  test('Quit VSCode session @vscode', async ({ page }) => {
    const homepageActions = new HomepageActions(page);
    const vscodeActions = new VSCodeActions(page);

    await vscodeActions.createVSCodeSession(false, 'VS Code Session');
    await expect(homepageActions.homepage.sessionByNameText('VS Code Session')).toBeVisible();
    await homepageActions.clickOnSessionCheckbox('VS Code Session');
    await homepageActions.homepage.quitButton.click();
    await expect(homepageActions.homepage.noProjects).toBeVisible({ timeout: 10_000 });
  });

  test('Force quit VSCode session @vscode', async ({ page }) => {
    const homepageActions = new HomepageActions(page);
    const vscodeActions = new VSCodeActions(page);

    await vscodeActions.createVSCodeSession(false, 'VS Code Session');
    await expect(homepageActions.homepage.sessionByNameText('VS Code Session')).toBeVisible();
    await homepageActions.homepage.sessionDetailsBtnBySessionName('VS Code Session').click();
    await expect(homepageActions.homepage.sessionDetailsDialogHeader).toContainText('Session Details', { timeout: 40_000 });
    await expect(homepageActions.homepage.forceQuit).toBeVisible();
    await homepageActions.homepage.forceQuit.click();
    await homepageActions.homepage.confirmForceQuit.click();
    await expect(homepageActions.homepage.noProjects).toBeVisible({ timeout: 30_000 });
  });

  test('Rename VSCode session @vscode', async ({ page }) => {
    const homepageActions = new HomepageActions(page);
    const vscodeActions = new VSCodeActions(page);
    const originalSessionName = 'VS Code Session';
    const renamedSessionName = 'Renamed VSCS';

    await vscodeActions.createVSCodeSession(false, originalSessionName);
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
