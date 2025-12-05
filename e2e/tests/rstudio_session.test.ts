import { test, expect } from '@playwright/test';
import { createUser } from '../actions/userCreation';
import { Homepage } from '../pages/homepage.page';
import { performLogin } from '../actions/login.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { IDE } from '../pages/ide_base.page';
import { IDEActions } from '../actions/ide_base.actions';
import { ConsolePane } from '../pages/console_pane.page';
import { ConsolePaneActions } from '../actions/console_pane.actions';
import { NewProjectWizard } from '../pages/ide_modals.page';
import { NewProjectWizardActions } from '../actions/ide_modals.actions';

test('Start new RStudio Session and navigate to it @smoke @rstudio', async ({ page }) => {
  /**
   * Test the start new session functionality.
   */
  // pushing new commit just for a check
  const sessionName = "Test RStudio Pro Session";
  const homepage = new Homepage(page);
  const homepageActions = new HomepageActions(page);
  const ide = new IDE(page);
  const ideActions = new IDEActions(page);
  const console = new ConsolePane(page);
  const consolePaneActions = new ConsolePaneActions(page);
  const newProjectWizard = new NewProjectWizard(page);
  const newProjectWizardActions = new NewProjectWizardActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  // Start a new RStudio Pro session
  await homepage.newSessionButton.click();
  await expect(homepage.newSessionDialog.title).toHaveText("New Session", { timeout: 10_000 });
  await homepage.newSessionDialog.ideTabByName("RStudio Pro").click();
  await homepage.newSessionDialog.sessionNameInput.fill(sessionName);
  await homepage.newSessionDialog.joinSessionCheckbox.click({ timeout: 10_000 });
  await expect(homepage.newSessionDialog.joinSessionCheckbox).not.toBeChecked({ timeout: 10_000 });

  const [request, response] = await Promise.all([
      page.waitForRequest('**/workspaces/new_session_url'),
      page.waitForResponse('**/workspaces/new_session_url'),
      homepage.newSessionDialog.launchButton.click()
  ]);

  const reqBody = JSON.parse(request.postData()!);
  expect(reqBody.workbench).toBe("RStudio");
  expect(reqBody.launch_parameters.name).toBe(sessionName);
  expect(reqBody.launch_parameters.cluster).toBe("Local");
  expect(reqBody.project_id).not.toBe("");

  const resBody = await response.json();
  expect(response.status()).toBe(200);
  for (const key of ["url", "id", "project_id"]) {
      const value = resBody[key];
      expect(value).toBeDefined();
      expect(typeof value).toBe('string');
      expect(value).not.toBe("");
  }

  await expect(page.getByText(sessionName)).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Starting" })).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("button", { name: "Active" })).toBeVisible({ timeout: 10_000 });
  await expect(page.getByRole("link", { name: sessionName })).toBeVisible({ timeout: 10_000 });
  await homepageActions.clickOnActiveSessionLinkFromHomepageBySessionName(sessionName);
  await ideActions.waitForPageToLoad();
});

test('Launch RStudio Pro and verify correct initialization @rstudio', async ({ page }) => {
  /**
   * Test RStudio Pro session launches correctly and all core components are visible.
   */
  const sessionName = "Test RStudio Pro Initialization";
  const homepageActions = new HomepageActions(page);
  const ide = new IDE(page);
  const ideActions = new IDEActions(page);
  const console = new ConsolePane(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  // Start a new RStudio Pro session with autoJoin
  await homepageActions.startNewSession({ sessionType: 'RStudio', autoJoin: true, sessionName });
  await ideActions.waitForPageToLoad();

  // Verify core RStudio UI elements are visible
  await expect(ide.rstudioLogo).toBeVisible({ timeout: 10_000 });
  await expect(ide.rstudioContainer).toBeVisible({ timeout: 10_000 });
  await expect(ide.projectMenu).toBeVisible({ timeout: 10_000 });
  await expect(console.consoleOutput).toBeVisible({ timeout: 10_000 });
  await expect(console.consoleInput).toBeVisible({ timeout: 10_000 });

  // Verify R version is displayed in console
  await expect(console.rVersionConsoleNotTabbed).toBeVisible({ timeout: 10_000 });

  // Verify console is ready for input by executing a simple command
  await console.clearConsoleBtn.click();
  await console.consoleInput.pressSequentially('2 + 2');
  await console.consoleInput.press('Enter');
  await expect(console.consoleOutput).toContainText('[1] 4', { timeout: 10_000 });
});

test('Test package installation and management @rstudio', async ({ page }) => {
  /**
   * Test installing and removing R packages in RStudio Pro.
   */
  const sessionName = "Test Package Management";
  const packageName = "jsonlite";
  const homepageActions = new HomepageActions(page);
  const ideActions = new IDEActions(page);
  const console = new ConsolePane(page);
  const consolePaneActions = new ConsolePaneActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  await homepageActions.startNewSession({ sessionType: 'RStudio', autoJoin: true, sessionName });
  await ideActions.waitForPageToLoad();

  // First, remove the package if it exists
  await consolePaneActions.clearConsoleAndBuffer();
  await console.consoleInput.pressSequentially(`if ("${packageName}" %in% rownames(installed.packages())) remove.packages("${packageName}")`);
  await console.consoleInput.press('Enter');
  await page.waitForTimeout(2000);

  // Install the package
  await consolePaneActions.installPackage(packageName, 60_000);

  // Verify package is installed by loading it
  await console.clearConsoleBtn.click();
  await console.consoleInput.pressSequentially(`library(${packageName})`);
  await console.consoleInput.press('Enter');
  await page.waitForTimeout(2000);

  // Verify no errors in loading the library
  const outputText = await console.consoleOutput.textContent();
  expect(outputText).not.toContain('Error');

  // Check package version
  await consolePaneActions.clearConsoleAndBuffer();
  await console.consoleInput.pressSequentially(`packageVersion("${packageName}")`);
  await console.consoleInput.press('Enter');
  await page.waitForTimeout(2000);

  // Verify version output contains the version pattern
  const versionOutput = await console.consoleOutput.textContent();
  expect(versionOutput).toContain('[1]');
  expect(versionOutput).toMatch(/\d+\.\d+\.\d+/);

});

test('Test project creation, saving, and closing @rstudio', async ({ page }) => {
  /**
   * Test complete project lifecycle: create, work in, save, close.
   */
  const sessionName = "Test Project Lifecycle";
  const projectName = "test_project_lifecycle";
  const homepage = new Homepage(page);
  const homepageActions = new HomepageActions(page);
  const ide = new IDE(page);
  const ideActions = new IDEActions(page);
  const console = new ConsolePane(page);
  const consolePaneActions = new ConsolePaneActions(page);
  const newProjectWizard = new NewProjectWizard(page);
  const newProjectWizardActions = new NewProjectWizardActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  await homepageActions.startNewSession({ sessionType: 'RStudio', autoJoin: true, sessionName });
  await ideActions.waitForPageToLoad();

  // Create a new project
  await consolePaneActions.createNewProject();
  await newProjectWizardActions.createProject(projectName);
  await ideActions.waitForPageToLoad();

  // Verify project is created and active
  await expect(ide.projectMenu).toContainText(projectName, { timeout: 10_000 });

  // Create a file in the project
  await consolePaneActions.clearConsoleAndBuffer();
  await console.consoleInput.pressSequentially(`write.csv(data.frame(x=1:5, y=6:10), "test_data.csv")`);
  await console.consoleInput.press('Enter');
  await page.waitForTimeout(2000);

  // Verify file was created
  await console.clearConsoleBtn.click();
  await console.consoleInput.pressSequentially(`file.exists("test_data.csv")`);
  await console.consoleInput.press('Enter');
  await expect(console.consoleOutput).toContainText('[1] TRUE', { timeout: 5_000 });

  // Close the project
  await ide.projectMenu.click();
  await expect(ide.projectMenuCloseProject).toBeVisible({ timeout: 5_000 });
  await ide.projectMenuCloseProject.click();

  // Verify project is closed (project menu shows "Project: (None)")
  await expect(ide.projectMenu).not.toContainText(projectName, { timeout: 10_000 });
});

test('Test RStudio Pro-specific functionality @rstudio', async ({ page }) => {
  /**
   * Test RStudio Pro-specific features: console execution, workspace, environment.
   */
  const sessionName = "Test RStudio Functionality";
  const homepageActions = new HomepageActions(page);
  const ideActions = new IDEActions(page);
  const console = new ConsolePane(page);
  const consolePaneActions = new ConsolePaneActions(page);
  const user = await createUser();
  await performLogin(page, user.username, user.password);

  await homepageActions.startNewSession({ sessionType: 'RStudio', autoJoin: true, sessionName });
  await ideActions.waitForPageToLoad();

  // Test variable creation and environment
  await consolePaneActions.clearConsoleAndBuffer();
  await console.consoleInput.pressSequentially('test_var <- "Hello RStudio"');
  await console.consoleInput.press('Enter');
  await page.waitForTimeout(1000);

  // Verify variable in console
  await console.consoleInput.pressSequentially('test_var');
  await console.consoleInput.press('Enter');
  await expect(console.consoleOutput).toContainText('Hello RStudio', { timeout: 5_000 });

  // Test function execution
  await console.clearConsoleBtn.click();
  await console.consoleInput.pressSequentially('mean(c(1, 2, 3, 4, 5))');
  await console.consoleInput.press('Enter');
  await expect(console.consoleOutput).toContainText('[1] 3', { timeout: 5_000 });

  // Test data frame operations
  await console.clearConsoleBtn.click();
  await console.consoleInput.pressSequentially('df <- data.frame(a=1:3, b=4:6)');
  await console.consoleInput.press('Enter');
  await page.waitForTimeout(1000);

  await console.consoleInput.pressSequentially('nrow(df)');
  await console.consoleInput.press('Enter');
  await expect(console.consoleOutput).toContainText('[1] 3', { timeout: 5_000 });

  // Test console clear functionality works
  await console.clearConsoleBtn.click();
  await page.waitForTimeout(500);

  // Verify console still works after clear by running another command
  await console.consoleInput.pressSequentially('TRUE');
  await console.consoleInput.press('Enter');
  await expect(console.consoleOutput).toContainText('[1] TRUE', { timeout: 5_000 });
});
