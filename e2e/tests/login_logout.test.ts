import { test, expect } from '@playwright/test'
import { createUser } from '../actions/userCreation';
import { Homepage } from '../pages/homepage.page';
import { HomepageActions } from '../actions/homepage.actions';
import { performLogin } from '../actions/login.actions';
import { RStudioSessionActions } from '../actions/rstudio_session.actions';


test('Successful login to Workbench and log out @smoke', async ({ page }) => {
  const user = await createUser();
  const homepage = new Homepage(page);
  const homepageActions = new HomepageActions(page);
  const rstudioSessionActions = new RStudioSessionActions(page);
  await performLogin(page, user.username, user.password);
  await expect(homepage.currentUser).toBeVisible({ timeout: 10_000 });
  await expect(homepage.currentUser).toHaveText(user.username, { timeout: 10_000 });
  await homepageActions.signOut();
})
