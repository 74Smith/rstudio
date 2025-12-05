import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { Homepage } from '../pages/homepage.page';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';

test('Start new JupyterLab Session and navigate to it @smoke @jupyterlab', async ({ page }) => {
  /**
   * Test the start new JupyterLab session functionality.
   */
  const sessionName = "Test JupyterLab Session";
  const homepage = new Homepage(page);
  const homepageActions = new HomepageActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  // Start a new JupyterLab session
  await homepage.newSessionButton.click();
  await expect(homepage.newSessionDialog.title).toHaveText("New Session", { timeout: 10_000 });
  await homepage.newSessionDialog.ideTabByName("JupyterLab").click();
  await homepage.newSessionDialog.sessionNameInput.fill(sessionName);
  await homepage.newSessionDialog.joinSessionCheckbox.click({ timeout: 10_000 });
  await expect(homepage.newSessionDialog.joinSessionCheckbox).not.toBeChecked({ timeout: 10_000 });

  const [request, response] = await Promise.all([
      page.waitForRequest('**/workspaces/new_session_url'),
      page.waitForResponse('**/workspaces/new_session_url'),
      homepage.newSessionDialog.launchButton.click()
  ]);

  const reqBody = JSON.parse(request.postData()!);
  expect(reqBody.workbench).toBe("JupyterLab");
  expect(reqBody.launch_parameters.name).toBe(sessionName);
  expect(reqBody.launch_parameters.cluster).toBe("Local");
  expect(reqBody.project_id).not.toBe("");

  const resBody = await response.json();
  expect(response.status()).toBe(200);
  for (const key of ["url", "id", "project_id"]) {
      const value = resBody[key];
      expect(value).toBeDefined();
      expect(typeof value).toBe('string');
      if (key !== "project_id") {
          expect(value).not.toBe("");
      }
  }


  await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Starting" })).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Active" })).toBeVisible({ timeout: 30_000 });
  await expect(page.getByRole("link", { name: sessionName })).toBeVisible({ timeout: 10_000 });
  await homepageActions.clickOnActiveSessionLinkFromHomepageBySessionName(sessionName);
});
