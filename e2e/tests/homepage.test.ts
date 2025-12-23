import { test, expect, Page, Request, Response } from '@playwright/test';
import { Homepage } from '../pages/homepage.page';
import { HomepageActions } from '../actions/homepage.actions';
import { IDE } from '../pages/ide_base.page';
import { IDEActions } from '../actions/ide_base.actions';
import { NewProjectWizard } from '../pages/ide_modals.page';
import { NewProjectWizardActions } from '../actions/ide_modals.actions';
import { ConsolePane } from '../pages/console_pane.page';
import { ConsolePaneActions } from '../actions/console_pane.actions';
import { createUser } from '../actions/userCreation';
import { performLogin } from '../actions/login.actions';

test.describe('Homepage Smoke @smoke @homepage', () => {
  
  let page: Page;
  let homepage: Homepage;
  let homepageActions: HomepageActions;
  let ide: IDE;
  let ideActions: IDEActions;
  let console: ConsolePane;
  let consolePaneActions: ConsolePaneActions;
  let newProjectWizard: NewProjectWizard;
  let newProjectWizardActions: NewProjectWizardActions;

  test.beforeEach(async ({ page: testPage }) => {
    page = testPage;
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    // Initialize page objects
    homepage = new Homepage(page);
    homepageActions = new HomepageActions(page);
    ide = new IDE(page);
    ideActions = new IDEActions(page);
    console = new ConsolePane(page);
    consolePaneActions = new ConsolePaneActions(page);
    newProjectWizard = new NewProjectWizard(page);
    newProjectWizardActions = new NewProjectWizardActions(page);

  });

  test('All homepage elements are visible @rstudio', async () => {
    /**
     * Test that the homepage elements are visible.
     */
    await expect(homepage.projectsTab).toBeVisible({ timeout: 10_000 });
    await expect(homepage.projectsTab).toHaveAttribute('data-status', 'active');
    await expect(homepage.projectsTab).toHaveAttribute('aria-current', 'page');

    await expect(homepage.jobsTab).toBeVisible({ timeout: 10_000 });
    await homepage.jobsTab.click();
    await expect(homepage.jobsTab.first()).toHaveAttribute('data-status', 'active');
    await expect(homepage.jobsTab.first()).toHaveAttribute('aria-current', 'page');

    await homepage.projectsTab.click();
    await expect(homepage.newSessionButton).toBeVisible({ timeout: 10_000 });
    await expect(homepage.suspendButton).toBeVisible({ timeout: 10_000 });
    await expect(homepage.quitButton).toBeVisible({ timeout: 10_000 });
    await expect(homepage.noProjects).toBeVisible({ timeout: 10_000 });
    await expect(homepage.currentUser).toBeVisible({ timeout: 10_000 });
    await expect(page.getByText('Get started by creating a new')).toBeVisible({ timeout: 10_000 });
    await expect(homepage.newSessionButtonOnEmptyState).toBeVisible({ timeout: 10_000 });

    // footer
    await expect(page.getByText('Posit Workbench')).toBeVisible({ timeout: 10_000 });
  });

  test('Start new session @rstudio', async () => {
    /**
     * Test start new session functionality works as expected.
     */
    const sessionName = 'Test RStudio Pro Session';

    // Start a new RStudio Pro session
    await homepage.newSessionButton.click();
    await expect(homepage.newSessionDialog.title).toHaveText('New Session', { timeout: 10_000 });
    await homepage.newSessionDialog.ideTabByName('RStudio Pro').click();
    await homepage.newSessionDialog.sessionNameInput.fill(sessionName);
    await homepage.newSessionDialog.joinSessionCheckbox.click({ timeout: 10_000 });
    await expect(homepage.newSessionDialog.joinSessionCheckbox).not.toBeChecked({ timeout: 10_000 });

    const requestPromise = page.waitForRequest('**/workspaces/new_session_url');
    const responsePromise = page.waitForResponse('**/workspaces/new_session_url');

    await homepage.newSessionDialog.launchButton.click();

    const request = await requestPromise;
    const response = await responsePromise;

    const reqBody = JSON.parse(request.postData() || '{}');
    expect(reqBody.workbench).toBe('RStudio');
    expect(reqBody.launch_parameters.name).toBe(sessionName);
    expect(reqBody.launch_parameters.cluster).toBe('Local');
    expect(reqBody.project_id).toBeTruthy();

    const resBody = await response.json();
    expect(response.status()).toBe(200);

    for (const key of ['url', 'id', 'project_id']) {
      const value = resBody[key];
      expect(typeof value).toBe('string');
      expect(value).toBeTruthy();
    }

    await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole('button', { name: 'Starting' })).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole('button', { name: 'Active' })).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole('link', { name: sessionName })).toBeVisible({ timeout: 10_000 });
  });

  test('Suspend and resume session @rstudio', async () => {
    /**
     * Test the suspend and resume session functionality.
     */
    const sessionName = 'Test Rstudio Pro RESUME Session';

    // Start a new RStudio Pro session
    await homepage.newSessionButton.click();
    await expect(homepage.newSessionDialog.title).toHaveText('New Session', { timeout: 10_000 });
    await homepage.newSessionDialog.ideTabByName('RStudio Pro').click();
    await homepage.newSessionDialog.sessionNameInput.fill(sessionName);
    await homepage.newSessionDialog.joinSessionCheckbox.click();
    await expect(homepage.newSessionDialog.joinSessionCheckbox).not.toBeChecked({ timeout: 10_000 });
    await homepage.newSessionDialog.launchButton.click();
    await expect(page.getByRole('button', { name: 'Starting' })).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole('button', { name: 'Active' })).toBeVisible({ timeout: 30_000 });

    await homepage.checkbox.click();
    await homepage.suspendButton.click();
    await expect(page.getByRole('button', { name: 'Suspending' })).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole('button', { name: 'Suspended' })).toBeVisible({ timeout: 60_000 });

    await page.getByText('Test Rstudio Pro RESUME').click();
    await expect(page.getByRole('tab', { name: 'RStudio Pro' })).toBeVisible();

    const reqUpdateSessionPromise = page.waitForRequest('**/workspaces/update_session_launch_params');
    const reqLaunchSessionPromise = page.waitForRequest('**/job_launcher_rpc/launch_session');
    const resUpdateSessionPromise = page.waitForResponse('**/workspaces/update_session_launch_params');
    const resLaunchSessionPromise = page.waitForResponse('**/job_launcher_rpc/launch_session');

    await homepage.newSessionDialog.launchButton.click();

    await expect(page.getByRole('button', { name: 'Resuming' })).toBeVisible({ timeout: 5_000 });
    await expect(page.getByRole('button', { name: 'Active' })).toBeVisible({ timeout: 30_000 });

    const updateSessionRequest = await reqUpdateSessionPromise;
    const launchSessionRequest = await reqLaunchSessionPromise;
    const updateSessionBody = JSON.parse(updateSessionRequest.postData() || '{}');
    const launchSessionBody = JSON.parse(launchSessionRequest.postData() || '{}');

    expect(updateSessionRequest.method()).toBe('POST');
    expect(launchSessionRequest.method()).toBe('POST');
    expect(updateSessionBody.launch_parameters.cluster).toBe('Local');
    expect(updateSessionBody.launch_parameters.name).toBe(sessionName);
    expect(updateSessionBody.session_id).toBeTruthy();
    expect(typeof updateSessionBody.session_id).toBe('string');

    expect(launchSessionBody.kwparams.launch_parameters.cluster).toBe('Local');
    expect(launchSessionBody.kwparams.launch_parameters.name).toBe(sessionName);
    expect(launchSessionBody.kwparams.session_url).toBeTruthy();
    expect(launchSessionBody.kwparams.username).toBeTruthy();
    expect(launchSessionBody.method).toBe('launch_session');

    const updateSessionResponse = await resUpdateSessionPromise;
    const launchSessionResponse = await resLaunchSessionPromise;

    const updateSessionResponseData = await updateSessionResponse.json();
    const launchSessionResponseData = await launchSessionResponse.json();

    expect(updateSessionResponse.status()).toBe(200);
    expect(launchSessionResponse.status()).toBe(200);
    expect(typeof updateSessionResponseData.url).toBe('string');
    expect(updateSessionResponseData.url).toBeTruthy();
    expect(typeof updateSessionResponseData.project_id).toBe('string');
    expect(updateSessionResponseData.project_id).toBeTruthy();
    expect(launchSessionResponseData.result).toBe(true);
  });

  test('Quit session @rstudio', async () => {
    /**
     * Test quit session functionality.
     */
    const sessionName = 'Test Rstudio Pro RESUME Session';

    // Start a new RStudio Pro session
    await homepage.newSessionButton.click();
    await expect(homepage.newSessionDialog.title).toHaveText('New Session', { timeout: 10_000 });
    await homepage.newSessionDialog.ideTabByName('RStudio Pro').click();
    await homepage.newSessionDialog.sessionNameInput.fill(sessionName);
    await homepage.newSessionDialog.joinSessionCheckbox.click();
    await expect(homepage.newSessionDialog.joinSessionCheckbox).not.toBeChecked({ timeout: 10_000 });
    await homepage.newSessionDialog.launchButton.click();
    await expect(page.getByRole('button', { name: 'Starting' })).toBeVisible({ timeout: 10_000 });
    await expect(page.getByRole('button', { name: 'Active' })).toBeVisible({ timeout: 60_000 });
    await expect(page.getByRole('link', { name: sessionName })).toBeVisible({ timeout: 10_000 });

    await homepage.checkbox.click();
    await homepage.quitButton.click();
    await expect(page.getByRole('link', { name: sessionName })).not.toBeVisible({ timeout: 10_000 });
  });

  test('Suspend button is disabled when checking not RStudio session @vscode', async () => {
    /**
     * Test to check if suspend button is disabled for non-RStudio sessions.
     */
    // Start a new VS Code session
    await homepage.newSessionButton.click();
    await expect(homepage.newSessionDialog.title).toHaveText('New Session', { timeout: 10_000 });
    await homepage.newSessionDialog.ideTabByName('VS Code').click();
    await homepage.newSessionDialog.sessionNameInput.fill('Test VS Code Suspend Button is Disabled');
    await homepage.newSessionDialog.joinSessionCheckbox.click();
    await expect(homepage.newSessionDialog.joinSessionCheckbox).not.toBeChecked({ timeout: 10_000 });
    await homepage.newSessionDialog.launchButton.click();

    // wait till the session is Active
    await expect(page.getByRole('button', { name: 'Starting' })).toBeVisible({ timeout: 20_000 });
    await expect(page.getByRole('button', { name: 'Active' })).toBeVisible({ timeout: 90_000 });

    // check if Suspend button stays disabled once the user chooses a VS Code session
    await homepage.checkbox.click();
    await expect(homepage.suspendButton).toBeDisabled({ timeout: 10_000 });
    await expect(homepage.quitButton).toBeEnabled({ timeout: 10_000 });
  });

  test('Last used IDE is saved in launcher @rstudio', async () => {
    /**
     * Test that the last used IDE is saved in the launcher.
     */
    const sessionName = 'Test RStudio Invalid Link Session';

    // Start a new RStudio Pro session
    await homepageActions.startNewSession({ sessionType: 'RStudio', autoJoin: true, sessionName });
    await ideActions.waitForPageToLoad();
    await ide.rstudioServerHomeBtn.click();
    await homepageActions.waitForPageToLoad();
    await homepage.newSessionButton.click();
    await expect(homepage.rStudioProIcon).toHaveAttribute('aria-selected', 'true');
  });

  test('Delete project from homepage @rstudio', async () => {
    /**
     * Test deleting a project from the homepage.
     */
    // Start a new RStudio Pro session
    await homepageActions.startNewSession({ sessionType: 'RStudio', autoJoin: true });
    await ideActions.waitForPageToLoad();

    // Create a new project
    const projectName = 'delete_this';

    await consolePaneActions.createNewProject();
    await newProjectWizardActions.createProject(projectName);

    // Quit session
    await console.consoleInput.pressSequentially('q()');
    await console.consoleInput.press('Enter');

    // Delete project from homepage
    await expect(page.getByRole('row', { name: projectName })).toBeVisible({ timeout: 10_000 });
    await expect(homepage.deleteProjBtn).toBeVisible({ timeout: 10_000 });
    await homepage.deleteProjBtn.click();
    await expect(page.getByRole('row', { name: projectName })).not.toBeVisible({ timeout: 10_000 });
  });
});
