import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';

/**
 * Page object for RStudio Terminal functionality
 */
export class Terminal extends PageObject {
  public terminalTab: Locator;
  public terminalConsole: Locator;
  public terminalOutput: Locator;
  public newTerminalBtn: Locator;
  public terminalShell: Locator;
  public terminalPrompt: Locator;

  constructor(page: Page) {
    super(page);

    this.terminalTab = page.locator('#rstudio_workbench_tab_terminal');
    this.terminalConsole = page.locator('#rstudio_terminal_output');
    this.terminalOutput = page.locator('[class*="terminal_output"]');
    this.newTerminalBtn = page.locator('[title="New Terminal"]');
    this.terminalShell = page.locator('#rstudio_shell_widget');
    this.terminalPrompt = page.locator('text=/[$#]\\s*$/');
  }

  /**
   * Click the terminal tab to bring it into focus
   */
  async clickTab(): Promise<void> {
    await this.terminalTab.click();
    await this.page.waitForTimeout(500);
  }

  /**
   * Wait for the terminal prompt to appear ($ or #)
   */
  async waitForPrompt(timeout: number = 10000): Promise<void> {
    await this.terminalPrompt.waitFor({ state: 'visible', timeout });
  }

  /**
   * Send a command to the terminal
   */
  async sendCommand(command: string): Promise<void> {
    await this.terminalConsole.click();
    await this.page.keyboard.type(command);
    await this.page.keyboard.press('Enter');
  }

  /**
   * Wait for specific text to appear in terminal output
   */
  async waitForText(text: string, timeout: number = 30000): Promise<void> {
    await this.page.locator(`#rstudio_terminal_output:has-text("${text}")`).waitFor({
      state: 'visible',
      timeout
    });
  }

  /**
   * Get all terminal output text
   */
  async getOutput(): Promise<string> {
    return await this.terminalConsole.textContent() || '';
  }

  /**
   * Clear terminal output (send clear command)
   */
  async clear(): Promise<void> {
    await this.sendCommand('clear');
    await this.page.waitForTimeout(500);
  }
}
