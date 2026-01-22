import { test, expect } from '@playwright/test';
import { VSCodeActions } from '../actions/vscode.actions';
import { HomepageActions } from '../actions/homepage.actions';
import { performLogin } from '../actions/login.actions';
import { createUser } from '../actions/userCreation';
import { execCommand } from '../utils/shellExec';

test.describe('VSCode Logs Tests', () => {
  test('VSCode default log location @vscode', async ({ page }) => {
    /**
     * Verify that vscode logs are saved to ~/.local/ if XDG_STATE_HOME is not set
     */
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    const homepageActions = new HomepageActions(page);
    const vscodeActions = new VSCodeActions(page);

    await homepageActions.waitForPageToLoad();
    await homepageActions.startNewSession({ sessionType: 'VS Code' });
    await vscodeActions.waitForPageToLoad();

    // Give VSCode some time to create log directories
    await page.waitForTimeout(5000);

    // Verify log path exists and contains timestamp directories
    const defaultLogPath = `${user.homedir}/.local/state/code-server/logs`;

    // Check if directory exists
    const checkDirExists = `sudo ls -ld ${defaultLogPath} 2>&1 | grep -q "^d" && echo "exists" || echo "not found"`;
    const dirExistsResult = execCommand(checkDirExists).toString().trim();
    expect(dirExistsResult).toBe('exists');

    // List contents and verify timestamp format directories exist
    const listLogs = `sudo ls ${defaultLogPath}`;
    const dirContents = execCommand(listLogs).toString();

    // VSCode creates log directories with timestamp format like: 20250120T123456
    const timestampDirRegex = /\d{8}T\d{6}/;
    expect(dirContents).toMatch(timestampDirRegex);
  });

  test('VSCode XDG_STATE_HOME log location @vscode', async ({ page }) => {
    /**
     * Verify that vscode logs are saved to the XDG_STATE_HOME path when it is set
     *
     * Note: This test requires XDG_STATE_HOME to be configured in /etc/rstudio/env-vars
     */
    const user = await createUser();
    await performLogin(page, user.username, user.password);

    const homepageActions = new HomepageActions(page);
    const vscodeActions = new VSCodeActions(page);

    // Check if XDG_STATE_HOME is set in env-vars
    console.log('\n=== Checking XDG_STATE_HOME configuration ===');

    // First check if the file exists
    const fileExists = `test -f /etc/rstudio/env-vars && echo "exists" || echo "not found"`;
    const fileExistsResult = execCommand(fileExists).toString().trim();
    console.log(`/etc/rstudio/env-vars file: ${fileExistsResult}`);

    if (fileExistsResult === 'exists') {
      // Show file contents
      const fileContents = execCommand(`sudo cat /etc/rstudio/env-vars 2>&1`).toString();
      console.log(`env-vars contents:\n${fileContents}`);
    }

    const checkXdgEnv = `grep -i XDG_STATE_HOME /etc/rstudio/env-vars 2>/dev/null || echo "not set"`;
    const xdgEnvResult = execCommand(checkXdgEnv).toString().trim();
    console.log(`XDG_STATE_HOME check result: ${xdgEnvResult}`);

    if (xdgEnvResult === 'not set') {
      console.log('\nXDG_STATE_HOME not configured in /etc/rstudio/env-vars - skipping test');
      console.log('To run this test, add XDG_STATE_HOME=/custom/path to /etc/rstudio/env-vars\n');
      test.skip();
      return;
    }

    // Extract XDG_STATE_HOME value from env-vars
    const xdgStateHome = xdgEnvResult.split('=')[1]?.trim().replace(/['"]/g, '');

    await homepageActions.waitForPageToLoad();
    await homepageActions.startNewSession({ sessionType: 'VS Code' });
    await vscodeActions.waitForPageToLoad();

    // Give VSCode some time to create log directories
    await page.waitForTimeout(5000);

    // Construct expected log path (XDG_STATE_HOME/code-server/logs)
    const xdgStatePath = `${xdgStateHome}/code-server/logs`;

    // Check if the XDG log directory exists
    const checkDirExists = `sudo ls -ld ${xdgStatePath} 2>&1 | grep -q "^d" && echo "exists" || echo "not found"`;
    const dirExistsResult = execCommand(checkDirExists).toString().trim();
    expect(dirExistsResult).toBe('exists');

    // List contents and verify timestamp format directories exist
    const listLogs = `sudo ls ${xdgStatePath}`;
    const dirContents = execCommand(listLogs).toString();

    // VSCode creates log directories with timestamp format like: 20250120T123456
    const timestampDirRegex = /\d{8}T\d{6}/;
    expect(dirContents).toMatch(timestampDirRegex);
  });
});
