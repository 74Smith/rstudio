import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { IDEActions } from '../actions/ide_base.actions';

test.describe('RStudio Session Management', () => {
  test('test_quit_RStudio - Verify quit button on homepage can quit an RStudio session @smoke @rstudio', async ({ page }) => {
    const sessionName = 'RStudio Pro Session';
    const homepageActions = new HomepageActions(page);
    const ideActions = new IDEActions(page);
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    // Wait for homepage to load after login
    await homepageActions.waitForPageToLoad();

    // Quit all existing sessions for clean test
    await homepageActions.tryQuitAllSessions();

    // Start a new RStudio session
    await homepageActions.waitForPageToLoad();
    await homepageActions.startNewSession({
      sessionType: 'RStudio',
      autoJoin: true,
      sessionName
    });

    // Wait for IDE to load
    await ideActions.waitForPageToLoad();

    // Navigate back to homepage
    await ideActions.clickRStudioServerHomeBtn();
    await homepageActions.waitForPageToLoad();

    // Verify homepage is visible
    await homepageActions.expectHomepageVisible(30000);

    // Verify session is visible
    await homepageActions.expectSessionVisible(sessionName);

    // Select session and quit
    await homepageActions.clickCheckboxBySessionName(sessionName);
    await homepageActions.clickQuitButton();

    // Verify "No projects" message appears
    await homepageActions.expectNoProjects(30000);
  });
});
