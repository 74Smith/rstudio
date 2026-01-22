import { Page, expect, BrowserContext } from '@playwright/test';
import { Positron } from '../pages/positron_session.page';
import { HomepageActions } from './homepage.actions';

export class PositronActions {
  readonly page: Page;
  readonly positron: Positron;

  constructor(page: Page) {
    this.page = page;
    this.positron = new Positron(page);
  }

  async goHomeViaPositWorkbenchBtn(): Promise<void> {
    await this.positron.positWorkbenchBtn.click();
  }

  async createPositronSession(
    autoJoin: boolean = false,
    sessionName?: string
  ): Promise<void> {
    const homepageActions = new HomepageActions(this.page);
    await homepageActions.waitForPageToLoad();
    await homepageActions.startNewSession({ sessionType: 'Positron', autoJoin, sessionName });
    await expect(homepageActions.homepage.sessionStatusBySessionName(sessionName || 'Positron Session'))
      .toContainText('Active', { timeout: 90_000 });
  }

  async waitForPageToLoad(retry: boolean = true): Promise<void> {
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

  async signoutInNewTab(context: BrowserContext): Promise<void> {
    const pageCountBefore = context.pages().length;
    const newPagePromise = context.waitForEvent('page', { timeout: 10_000 });
    await this.goHomeViaPositWorkbenchBtn();

    let homepagePage: Page;
    try {
      homepagePage = await newPagePromise;
      await homepagePage.waitForLoadState('load');
    } catch (error) {
      // If no new page was created, check if we navigated in the same tab
      const pages = context.pages();
      if (pages.length === pageCountBefore) {
        // Same tab navigation
        homepagePage = this.page;
        await this.page.waitForLoadState('load');
      } else {
        throw error;
      }
    }

    const homepageActions = new HomepageActions(homepagePage);
    await homepageActions.waitForPageToLoad();
    await homepageActions.signOut();

    // Switch back to the first tab (Positron session)
    const pages = context.pages();
    await pages[0].bringToFront();
  }

  async quitSessionsInNewTab(context: BrowserContext): Promise<void> {
    const pageCountBefore = context.pages().length;
    const newPagePromise = context.waitForEvent('page', { timeout: 10_000 });
    await this.goHomeViaPositWorkbenchBtn();

    let homepagePage: Page;
    try {
      homepagePage = await newPagePromise;
      await homepagePage.waitForLoadState('load');
    } catch (error) {
      // If no new page was created, check if we navigated in the same tab
      const pages = context.pages();
      if (pages.length === pageCountBefore) {
        // Same tab navigation
        homepagePage = this.page;
        await this.page.waitForLoadState('load');
      } else {
        throw error;
      }
    }

    const homepageActions = new HomepageActions(homepagePage);
    await homepageActions.waitForPageToLoad();
    await expect(homepageActions.homepage.homepageHeader).toBeVisible({ timeout: 10_000 });
    await homepageActions.quitSessionByName("Positron Pro Session");

    // Switch back to the first tab (Positron session)
    const pages = context.pages();
    await pages[0].bringToFront();
  }

  async verifyCannotOpenFile(): Promise<void> {
    await this.page.keyboard.press('Control+o');
    await this.page.waitForTimeout(3000);
    await expect(this.positron.openFileOrFolderInput).not.toBeVisible();
  }

  async verifyCannotOpenFolder(): Promise<void> {
    // The dialog blocks interaction, so we verify by checking that keyboard shortcuts don't work
    await this.page.keyboard.press('Control+Shift+e');
    await this.page.waitForTimeout(1000);

    // The open folder button might be visible but the dialog prevents clicking it
    // Try the keyboard shortcut to open folder and verify the input doesn't appear
    await this.page.keyboard.press('Control+k');
    await this.page.keyboard.press('Control+o');
    await this.page.waitForTimeout(3000);
    await expect(this.positron.openFileOrFolderInput).not.toBeVisible();
  }

  async verifySessionPopupVisible(
    popupText: string,
    actionText: string
  ): Promise<void> {
    await expect(this.positron.sessionDialogPopup).toBeVisible({ timeout: 10_000 });
    await expect(this.positron.sessionDialogPopup).toContainText(popupText);
    await expect(this.positron.sessionDialogActionButton).toContainText(actionText);
  }
}
