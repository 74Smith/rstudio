import { Page, expect, BrowserContext } from '@playwright/test';
import { VSCode } from '../pages/vscode_session.page';
import { HomepageActions } from './homepage.actions';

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

  async closeAllEditors(): Promise<void> {
    await this.page.keyboard.press('Control+k');
    await this.page.keyboard.press('Control+w');
  }

  async goHomeViaPositWorkbenchBtn(): Promise<void> {
    await this.vscode.positWorkbenchBtn.click();
  }

  async makeSureProxiedListIsVisible(): Promise<void> {
    const isVisible = await this.vscode.proxiedServersListHeader.isVisible();
    if (!isVisible) {
      await this.vscode.positMenuBarIcon.click();
    }
    await expect(this.vscode.proxiedServersListHeader).toBeVisible({ timeout: 10_000 });
    await this.vscode.positMenuBarIcon.isVisible();
    await this.vscode.positMenuBarIcon.click();
    await this.vscode.terminalOutput.isVisible();
  }

  async waitForTerminalPrompt(timeout: number = 30000): Promise<void> {
    await this.page.waitForTimeout(2000);
    const startTime = Date.now();
    while (Date.now() - startTime < timeout) {
      const terminalText = await this.vscode.terminalOutput.textContent() || '';
      const temtem = await this.vscode.terminalOutput.innerText();
      if (terminalText.includes('$') || terminalText.includes('>')) {
        return;
      }
      await this.page.waitForTimeout(500);
    }
    throw new Error(`Terminal prompt not found within ${timeout}ms`);
  }

  async createVSCodeSession(
    autoJoin: boolean = false,
    sessionName?: string
  ): Promise<void> {
    const homepageActions = new HomepageActions(this.page);
    await homepageActions.waitForPageToLoad();
    await homepageActions.startNewSession({ sessionType: 'VS Code', autoJoin, sessionName });
    await expect(homepageActions.homepage.sessionStatusBySessionName(sessionName || 'VS Code Session'))
      .toContainText('Active', { timeout: 90_000 });
  }

  async getProxiedLinkCount(): Promise<number> {
    return await this.vscode.proxiedAppLink.count();
  }

  async clickProxyLink(): Promise<void> {
    await this.vscode.proxiedAppLink.first().click();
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

    // Switch back to the first tab (VSCode session)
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
    await homepageActions.quitSessionByName("VS Code Session");

    // Switch back to the first tab (VSCode session)
    const pages = context.pages();
    await pages[0].bringToFront();
  }

  async verifyCannotOpenFile(): Promise<void> {
    await this.page.keyboard.press('Control+o');
    await this.page.waitForTimeout(3000);
    await expect(this.vscode.openFileOrFolderInput).not.toBeVisible();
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
    await expect(this.vscode.openFileOrFolderInput).not.toBeVisible();
  }

  async verifySessionPopupVisible(
    popupText: string,
    actionText: string
  ): Promise<void> {
    await expect(this.vscode.sessionDialogPopup).toBeVisible({ timeout: 10_000 });
    await expect(this.vscode.sessionDialogPopup).toContainText(popupText);
    await expect(this.vscode.sessionDialogActionButton).toContainText(actionText);
  }
}
