import { Page, expect } from '@playwright/test';
import { VSCode } from '../pages/vscode_session.page';

export class VSCodeActions {
  readonly page: Page;
  readonly vscode: VSCode;

  constructor(page: Page) {
    this.page = page;
    this.vscode = new VSCode(page);
  }

  async waitForPageToLoad(retry: boolean = true): Promise<void> {
    try {
      await expect(this.vscode.statusProblems).toBeVisible({ timeout: 180_000 });
      await this.trustAuthorsModalDialogIfVisible(2);
      await expect(this.vscode.positWorkbenchBtn).toBeVisible({ timeout: 60_000 });
      await this.closeDialogIfVisible();
    } catch (error) {
      if (retry) {
        await this.page.reload();
        await this.waitForPageToLoad(false);
      } else {
        throw error;
      }
    }
  }

  async closeDialogIfVisible(): Promise<void> {
    try {
      await expect(this.vscode.closeDialogBtn).toBeVisible({ timeout: 5_000 });
      await this.vscode.closeDialogBtn.click();
      await expect(this.vscode.closeDialogBtn).not.toBeVisible({ timeout: 5_000 });
    } catch {
      // Dialog not visible, continue
    }
  }

  async trustAuthorsModalDialogIfVisible(timeout: number = 4): Promise<void> {
    try {
      await expect(this.vscode.modalYesTrustBtn).toBeVisible({ timeout: timeout * 1000 });
      await this.vscode.modalTrustCheckbox.click();
      await this.vscode.modalYesTrustBtn.click();
      await expect(this.vscode.modalTrustCheckbox).not.toBeVisible({ timeout: 5_000 });
    } catch {
      // Dialog not visible, continue
    }
  }
}
