import { Page, expect } from '@playwright/test';
import { Positron } from '../pages/positron_session.page';

export class PositronActions {
  readonly page: Page;
  readonly positron: Positron;

  constructor(page: Page) {
    this.page = page;
    this.positron = new Positron(page);
  }

  async waitForPageToLoad(retry: boolean = true, waitForExtensions: boolean = true): Promise<void> {
    try {
      await expect(this.positron.statusProblems).toBeVisible({ timeout: 120_000 });
      await this.trustAuthorsModalDialogIfVisible(2);
      await expect(this.positron.positWorkbenchBtn).toBeVisible({ timeout: 60_000 });
      await this.closeDialogIfVisible();

      // Wait for session selector to be visible before checking interpreter status
      await expect(this.positron.sessionSelector).toBeVisible({ timeout: 30_000 });

      if (!(await this.isInterpreterLoaded())) {
        await this.selectInterpreter();
      }
    } catch (error) {
      if (retry) {
        await this.page.reload();
        await this.waitForPageToLoad(false);
      } else {
        throw error;
      }
    }
  }

  async selectInterpreter(interpreterName: string = 'R 4.4', startNewInterpreter: boolean = false): Promise<void> {
    await this.positron.sessionSelector.click();
    await expect(this.positron.startSessionInput).toBeVisible({ timeout: 15_000 });
    await this.page.waitForTimeout(2000);

    if (startNewInterpreter) {
      await this.positron.startSessionInput.fill('New Interpreter Session');
      await this.positron.startSessionInput.press('Enter');
      await this.page.waitForTimeout(2000);
    }

    if (interpreterName) {
      await this.positron.startSessionInput.fill(interpreterName);
      await this.page.waitForTimeout(2000);
    }

    await this.positron.startSessionInput.press('Enter');
    await expect(this.positron.sessionSelector).toHaveAttribute('aria-label', 'Select Interpreter Session', { timeout: 30_000 });
    await expect(this.positron.sessionSelector).toContainText(interpreterName, { timeout: 30_000 });
  }

  async isInterpreterLoaded(): Promise<boolean> {
    try {
      await expect(this.positron.sessionSelector).toHaveAttribute('aria-label', 'Select Interpreter Session', { timeout: 30_000 });
      return true;
    } catch {
      try {
        await expect(this.positron.sessionSelector).toHaveAttribute('aria-label', 'Start New Interpreter Session');
        return false;
      } catch {
        return false;
      }
    }
  }

  async closeDialogIfVisible(): Promise<void> {
    try {
      await expect(this.positron.closeDialogBtn).toBeVisible({ timeout: 5_000 });
      await this.positron.closeDialogBtn.click();
      await expect(this.positron.closeDialogBtn).not.toBeVisible({ timeout: 5_000 });
    } catch {
      // Dialog not visible, continue
    }
  }

  async trustAuthorsModalDialogIfVisible(timeout: number = 4): Promise<void> {
    try {
      await expect(this.positron.modalYesTrustBtn).toBeVisible({ timeout: timeout * 1000 });
      await this.positron.modalTrustCheckbox.click();
      await this.positron.modalYesTrustBtn.click();
      await expect(this.positron.modalTrustCheckbox).not.toBeVisible({ timeout: 5_000 });
    } catch {
      // Dialog not visible, continue
    }
  }
}
