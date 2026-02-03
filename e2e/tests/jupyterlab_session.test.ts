import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { Homepage } from '../pages/homepage.page';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { JupyterLab } from '../pages/jupyterlab_session.page';
import { JupyterLabActions } from '../actions/jupyterlab_session.actions';

test('JupyterLab session creation with API validation and Python notebook execution @smoke @jupyterlab', async ({ page }) => {
    /**
     * Test JupyterLab Session creation flow including API validation, state transitions, and Python code execution.
     */
    const sessionName = "Test JupyterLab Session";
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);
    const jupyterLab = new JupyterLab(page);
    const jupyterLabActions = new JupyterLabActions(jupyterLab);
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

  // Wait for JupyterLab to load
    await jupyterLabActions.waitForPageToLoad();

    // Click Python 3 notebook launcher icon
    await jupyterLab.python3NotebookLauncherIcon.click();

    // Wait for code input to be visible
    await jupyterLab.codeLineIn.waitFor({ state: 'visible', timeout: 10000 });

    // Time for all elements to load and avoid TypeError: rect is undefined
    await jupyterLab.page.waitForTimeout(3000);

    // Type code
    await jupyterLab.codeLineIn.fill('x = 5\ny = 8\ny + x');

    // Run the cell
    await jupyterLab.runBtn.click();

    // Wait for output and verify result
    await jupyterLab.outputResult.waitFor({ state: 'visible', timeout: 10000 });
    await expect(jupyterLab.outputResult).toContainText('13');

    // Clean up
    await jupyterLabActions.closeAllTabs();
});

test('JupyterLab Posit extension installed @jupyterlab', async ({ page }) => {
    const sessionName = "Test JupyterLab Extension";
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);
    const jupyterLab = new JupyterLab(page);
    const jupyterLabActions = new JupyterLabActions(jupyterLab);
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    // Start a new JupyterLab session
    await homepageActions.startNewSession({ sessionType: 'JupyterLab', autoJoin: true, sessionName })

    // Wait for JupyterLab to load
    await jupyterLabActions.waitForPageToLoad();

    // Open extension manager sidebar
    await jupyterLab.extensionManagerSideBar.click();

    // Check if extension manager needs to be enabled
    const enableButton = jupyterLab.enableExtensionManager;
    if (await enableButton.isVisible({ timeout: 5_000 }).catch(() => false)) {
      await enableButton.click();
      await page.waitForTimeout(1000);
    }

    // Verify the Posit JupyterLab extension is visible
    await expect(jupyterLab.jupyterLabExtension).toBeVisible({ timeout: 10_000 });

    // Clean up
    await jupyterLabActions.closeAllTabs();
});

// skipping for now, need to address same isssue with terminal as VS code and Positron, follow up PR will be created
test.skip('JupyterLab terminal execution @jupyterlab', async ({ page }) => {
    const sessionName = "Test JupyterLab Terminal";
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);
    const jupyterLab = new JupyterLab(page);
    const jupyterLabActions = new JupyterLabActions(jupyterLab);
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    // Start a new JupyterLab session
    await homepageActions.startNewSession({ sessionType: 'JupyterLab', autoJoin: true, sessionName })

    // Wait for JupyterLab to load
    await jupyterLabActions.waitForPageToLoad();

    // Open terminal
    await jupyterLabActions.openTerminal();

    // Wait for terminal to be visible and execute a command
    await jupyterLab.terminal.waitFor({ state: 'visible', timeout: 10_000 });

    // Type and execute a simple command
    await jupyterLab.terminal.fill('echo "test-$(( 5 + 3 ))"');
    await jupyterLab.terminal.press('Enter');

    // Verify the output appears in terminal
    await expect(jupyterLab.terminal).toContainText('test-8', { timeout: 10_000 });

    // Clean up
    await jupyterLabActions.closeAllTabs();
  });

  test('JupyterLab home button navigation @jupyterlab', async ({ page }) => {
    const sessionName = "Test JupyterLab Home Button";
    const homepage = new Homepage(page);
    const homepageActions = new HomepageActions(page);
    const jupyterLab = new JupyterLab(page);
    const jupyterLabActions = new JupyterLabActions(jupyterLab);
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    // Start a new JupyterLab session
    await homepageActions.startNewSession({ sessionType: 'JupyterLab', autoJoin: true, sessionName })

    // Wait for JupyterLab to load
    await jupyterLabActions.waitForPageToLoad();

    // Click the Posit home button to return to homepage
    await jupyterLab.positHomeButton.click();

    // Verify we're back on the homepage
    await expect(homepage.newSessionButton).toBeVisible({ timeout: 10_000 });
    await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
  });
