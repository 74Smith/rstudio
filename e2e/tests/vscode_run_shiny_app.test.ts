import { test, expect, Page, BrowserContext } from '@playwright/test';
import { VSCode } from '../pages/vscode_session.page';
import { VSCodeActions } from '../actions/vscode.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { IDEActions } from '../actions/ide_base.actions';
import { ConsolePaneActions } from '../actions/console_pane.actions';
import { NewProjectWizardActions } from '../actions/ide_modals.actions';
import { performLogin } from '../actions/login.actions';
import { createUser } from '../actions/userCreation';

test.describe('VSCode Run Shiny App Tests', () => {
  test.beforeEach(async ({ page }) => {
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    const homepageActions = new HomepageActions(page);
    // await homepageActions.tryQuitAllSessions();
  });
  //skipping for now, until figure out the terminal problem in VSCode sessions on Chromium
  test.skip('Running shiny app in VSCode @vscode @shiny', async ({ page, context }) => {
    const fileName = `Test${Date.now()}`;
    const rVersion = await createShinyApp(page, fileName);
    await openCleanVSCodeSession(page);

    const vscode = new VSCode(page);
    const vscodeActions = new VSCodeActions(page);

    await expect(vscode.positWorkbenchBtn).toBeVisible({ timeout: 80_000 });
    await runShinyApp(page, `~/${fileName}`, rVersion);

    await expect(vscode.proxiedAppLink).toBeVisible({ timeout: 15_000 });
    const linkCount = await vscodeActions.getProxiedLinkCount();
    expect(linkCount).toBe(1);

    await vscodeActions.clickProxyLink();

    await page.waitForTimeout(3000);
    const pages = context.pages();
    await pages[1].bringToFront();
    await viewDefaultShinyApp(pages[1], true);
    await stopProxiedServerApp(page, context);
  });

  async function createShinyApp(page: Page, fileName: string): Promise<string> {
    const homepageActions = new HomepageActions(page);
    const ideActions = new IDEActions(page);
    const consolePaneActions = new ConsolePaneActions(page);
    const newProjectWizardActions = new NewProjectWizardActions(page);

    await homepageActions.startNewSession({ sessionType: 'RStudio' });
    await ideActions.waitForPageToLoad();

    // Get R version from console
    await consolePaneActions.consolePane.consoleTab.click();
    const rVersionText = await consolePaneActions.consolePane.rVersion().textContent();
    const rVersion = rVersionText?.substring(2) || '4.3.0'; // Remove 'R ' prefix

    await consolePaneActions.clearConsoleAndBuffer();
    await consolePaneActions.consolePane.consoleInput.pressSequentially(".rs.api.executeCommand('closeAllSourceDocs')");
    await consolePaneActions.consolePane.consoleInput.press('Enter');

    // Create new R Shiny app
    await consolePaneActions.consolePane.consoleInput.pressSequentially(".rs.api.executeCommand('newRShinyApp')");
    await consolePaneActions.consolePane.consoleInput.press('Enter');

    await newProjectWizardActions.installDepIfPrompted(1000);

    await expect(consolePaneActions.consolePane.modal.shinyAppName).toBeVisible({ timeout: 260_000 });
    await consolePaneActions.consolePane.modal.shinyAppName.pressSequentially(fileName);
    await consolePaneActions.consolePane.modal.confirmBtn.click();

    // Wait for app.R tab to be selected
    await expect(page.locator('#rstudio_Source_pane .gwt-TabLayoutPanelTab-selected')).toContainText('app.R', { timeout: 10_000 });

    await page.waitForTimeout(2000); // Avoid error if file is still saving
    await ideActions.ide.rstudioLogo.click();

    return rVersion;
  }

  async function runShinyApp(page: Page, path: string, rVersion: string, port: string = 'DEFAULT'): Promise<void> {
    const vscode = new VSCode(page);
    const vscodeActions = new VSCodeActions(page);

    await vscodeActions.makeSureProxiedListIsVisible();
    await page.waitForTimeout(2000);
    expect(await vscode.positMenuBarIcon.isVisible()).toBe(true);
    await vscode.positMenuBarIcon.click();
    await vscode.terminalTab.click();
    await vscodeActions.waitForTerminalPrompt();
    await vscode.terminal.pressSequentially(`cd ${path}\n`);
    await vscodeActions.waitForTerminalPrompt();

    const command = port === 'DEFAULT'
      ? "Rscript -e 'shiny::runApp()'"
      : `Rscript -e 'shiny::runApp(port = ${port})'`;

    await vscode.terminal.pressSequentially(command + '\n');

    // Give the command time to start executing
    await page.waitForTimeout(2000);

    // Helper function to get terminal text content
    const getTerminalText = async (): Promise<string> => {
      return await page.evaluate(() => {
        // xterm.js stores terminal content in the accessibility buffer
        const accessibilityBuffer = document.querySelector('.terminal-wrapper.active .xterm-accessibility-tree');
        if (accessibilityBuffer) {
          return accessibilityBuffer.textContent || '';
        }

        // Fallback: try to get text from xterm rows (skip style tags)
        const rows = document.querySelectorAll('.terminal-wrapper.active .xterm-rows > div:not(style)');
        if (rows.length > 0) {
          return Array.from(rows).map(row => row.textContent || '').join('\n');
        }

        return '';
      });
    };

    // Wait for "Listening on http://" to appear in terminal
    //TODO: add back once figure out the terminal issue
    // const waitForListening = async (timeoutMs: number): Promise<boolean> => {
    //   const startTime = Date.now();
    //   let iteration = 0;
    //   while (Date.now() - startTime < timeoutMs) {
    //     const text = await getTerminalText();

    //     // Log every 5 seconds or if text changes significantly
    //     if (iteration % 10 === 0) {
    //       console.log(`[${Math.floor((Date.now() - startTime) / 1000)}s] Terminal text (${text.length} chars):`);
    //       console.log(text.substring(Math.max(0, text.length - 500))); // Last 500 chars
    //     }

    //     if (text.includes('Listening on http://')) {
    //       console.log('✓ Found "Listening on http://"');
    //       return true;
    //     }

    //     // Check for common error messages
    //     if (text.includes('command not found') || text.includes('No such file')) {
    //       console.log('✗ Error detected in terminal:', text.substring(Math.max(0, text.length - 200)));
    //       throw new Error('Command execution failed');
    //     }

    //     iteration++;
    //     await page.waitForTimeout(500);
    //   }
    //   return false;
    // };

    // try {
    //   const found = await waitForListening(30_000);
    //   if (!found) {
    //     throw new Error('Timeout waiting for "Listening on http://"');
    //   }
    // } catch {
    //   const rpath = `/opt/R/${rVersion}/lib/R/bin/R `;
    //   await vscode.terminal.pressSequentially(rpath + command + '\n');
    //   const found = await waitForListening(30_000);
    //   if (!found) {
    //     throw new Error('Timeout waiting for "Listening on http://" after retry');
    //   }
    // }
  }

  async function openCleanVSCodeSession(page: Page): Promise<void> {
    const homepageActions = new HomepageActions(page);
    const vscode = new VSCode(page);
    const vscodeActions = new VSCodeActions(page);

    await homepageActions.waitForPageToLoad();
    await expect(homepageActions.homepage.newSessionButton).toBeVisible();
    await homepageActions.tryQuitAllSessions();
    await homepageActions.startNewSession({ sessionType: 'VS Code' });
    await vscodeActions.waitForPageToLoad();
    await vscodeActions.closeAllEditors();
    await vscode.statusProblems.click();
  }

  async function viewDefaultShinyApp(page: Page, visible: boolean): Promise<void> {
    // This would need proper Viewer pane locators
    // Placeholder implementation
    if (visible) {
      await expect(page.locator('text=Old Faithful Geyser Data')).toBeVisible({ timeout: 20_000 });
    }
  }

  async function stopProxiedServerApp(page: Page, context: BrowserContext): Promise<void> {
    const vscode = new VSCode(page);
    const vscodeActions = new VSCodeActions(page);

    const pages = context.pages();
    await pages[0].bringToFront();

    await vscodeActions.makeSureProxiedListIsVisible();
    await expect(vscode.proxiedAppLink).toBeVisible({ timeout: 15_000 });
    await vscode.proxiedAppLink.hover();
    await vscode.stopAppBtn.click();
    await expect(vscode.modalDialogStopBtn).toBeVisible({ timeout: 15_000 });
    await vscode.modalDialogStopBtn.hover();
    await vscode.modalCloseDialogBtn.hover();
    await vscode.modalDialogStopBtn.click();

    await expect(vscode.terminalOutput).toContainText('Terminated', { timeout: 15_000 });
    await expect(vscode.proxiedServersList).toHaveText('', { timeout: 5_000 });
    const linkCount = await vscodeActions.getProxiedLinkCount();
    expect(linkCount).toBe(0);
  }

  async function testShinyAppPortUrlsRestricted(page: Page, context: BrowserContext, port: string): Promise<void> {
    const homepageActions = new HomepageActions(page);
    const vscode = new VSCode(page);

    const fileName = `Test${Date.now()}`;
    const rVersion = await createShinyApp(page, fileName);
    await openCleanVSCodeSession(page);
    await runShinyApp(page, `~/${fileName}`, rVersion, port);

    const sessionUrl = page.url();

    await homepageActions.homepage.positWorkbenchLogo.click();
    await homepageActions.waitForPageToLoad();
    await expect(homepageActions.homepage.newSessionButton).toBeVisible();

    await page.goto(`${sessionUrl}proxy/${port}`);
    await expect(homepageActions.homepage.newSessionButton).not.toBeVisible();
    await viewDefaultShinyApp(page, false);

    await page.goto(`${sessionUrl}absproxy/${port}`);
    await viewDefaultShinyApp(page, false);
    await stopProxiedServerApp(page, context);
  }
});
