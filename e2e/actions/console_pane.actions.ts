import { Page, expect } from '@playwright/test';
import { ConsolePane } from '../pages/console_pane.page';

export class ConsolePaneActions {
  readonly page: Page;
  readonly consolePane: ConsolePane;

  constructor(page: Page) {
    this.page = page;
    this.consolePane = new ConsolePane(page);
  }

  async createNewProject(): Promise<void> {
    await this.clearConsoleAndBuffer();
    await this.consolePane.consoleInput.pressSequentially(".rs.api.writeRStudioPreference('save_workspace', 'never')");
    await this.consolePane.consoleInput.press('Enter');
    await this.consolePane.consoleInput.pressSequentially(".rs.api.executeCommand('newProject')");
    await this.consolePane.consoleInput.press('Enter');
    await this.consolePane.modal.yesBtn.click();
  }

  async clearConsoleAndBuffer(): Promise<void> {
    await expect(this.consolePane.consoleOutput).toBeVisible({ timeout: 10_000 });

    try {
      await expect(this.consolePane.interruptRBtn).not.toBeVisible({ timeout: 20_000 });
    } catch (error) {
      await this.page.reload();
      await expect(this.consolePane.ide.rstudioContainer).toBeVisible({ timeout: 10_000 });
      await expect(this.consolePane.consoleOutput).toBeVisible({ timeout: 10_000 });
      await expect(this.consolePane.interruptRBtn).not.toBeVisible({ timeout: 20_000 });
    }

    await this.consolePane.clearConsoleBtn.click();
  }

  async installPackage(packageName: string, maxTimeout: number): Promise<void> {
    await this.consolePane.consoleTab.click();
    await this.clearConsoleAndBuffer();
    await expect(this.consolePane.consoleInput).toBeVisible({ timeout: 10_000 });
    await this.consolePane.consoleInput.pressSequentially(`install.packages('${packageName}')`);
    await this.consolePane.consoleInput.press('Enter');
    await expect(this.consolePane.consoleOutput).toContainText(`DONE (${packageName})`, { timeout: maxTimeout });
  }

  async closeAllBuffersWithoutSaving(): Promise<void> {
    await this.clearConsoleAndBuffer();
    await this.consolePane.consoleInput.pressSequentially('.rs.api.closeAllSourceBuffersWithoutSaving()');
    await this.consolePane.consoleInput.press('Enter');
  }
}
