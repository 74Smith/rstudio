import { Page, expect } from '@playwright/test';
import { IDE } from '../pages/ide_base.page';

export class IDEActions {
  readonly page: Page;
  readonly ide: IDE;

  constructor(page: Page) {
    this.page = page;
    this.ide = new IDE(page);
  }

  async waitForPageToLoad(): Promise<void> {
    await expect(this.ide.rstudioContainer).toBeVisible({ timeout: 60_000 });
  }

  async isRstudioVisible(maxTimeout: number): Promise<boolean> {
    try {
      await expect(this.ide.rstudioContainer).toBeVisible({ timeout: maxTimeout * 1000 });
      return true;
    } catch (error) {
      return false;
    }
  }

  async clickRStudioServerHomeBtn(): Promise<void> {
    await this.ide.rstudioServerHomeBtn.click();
  }

  async expectRStudioContainerVisible(timeout: number = 60000): Promise<void> {
    await expect(this.ide.rstudioContainer).toBeVisible({ timeout });
  }
}
