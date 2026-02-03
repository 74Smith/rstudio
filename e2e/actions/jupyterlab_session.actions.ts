import { Page } from '@playwright/test';
  import { JupyterLab } from '../pages/jupyterlab_session.page';

  export class JupyterLabActions {
    private jupyterLab: JupyterLab;
    private page: Page;
    private isMac: boolean;

    constructor(jupyterLab: JupyterLab) {
      this.jupyterLab = jupyterLab;
      this.page = jupyterLab.page;
      this.isMac = process.platform === 'darwin';
    }

    /**
     * Wait for JupyterLab page to fully load
     * @param timeout - Maximum time to wait in milliseconds (default: 60000)
     */
    async waitForPageToLoad(timeout: number = 60000): Promise<void> {
      await this.jupyterLab.launcherTab.waitFor({ state: 'visible', timeout });
      await this.closeAllTabs();
    }

    /**
     * Close all open tabs in JupyterLab
     */
    async closeAllTabs(): Promise<void> {
      await this.jupyterLab.launcherTab.waitFor({ state: 'visible', timeout: 10000 });

      // Press Escape twice to close any modals
      await this.jupyterLab.launcherTab.press('Escape');
      await this.page.waitForTimeout(1000);
      await this.jupyterLab.launcherTab.press('Escape');
      await this.page.waitForTimeout(1000);

      // Open command palette (Ctrl+Shift+C on Linux, Command+Shift+C on Mac)
      // Click on empty space in launcher to ensure focus
      await this.jupyterLab.launcherTab.click({ position: { x: 10, y: 10 } });
      await this.page.waitForTimeout(500);
      const modifier = this.isMac ? 'Meta' : 'Control';
      await this.page.keyboard.press(`${modifier}+Shift+C`);
      await this.page.waitForTimeout(500);
      await this.jupyterLab.commandPalette.waitFor({ state: 'visible', timeout: 10000 });

      // Type "Close All Tabs" slowly
      await this.jupyterLab.commandPalette.pressSequentially('Close All Tabs', { delay: 100 });
      await this.jupyterLab.commandPalette.press('Enter');

      // Click discard button if visible
      await this.clickDiscardBtnIfVisible();
    }

    /**
     * Click the discard button if it's visible
     */
    async clickDiscardBtnIfVisible(): Promise<void> {
      try {
        await this.jupyterLab.discardBtn.waitFor({ state: 'visible', timeout: 2000 });
        await this.jupyterLab.discardBtn.click();
        await this.jupyterLab.discardBtn.waitFor({ state: 'hidden', timeout: 5000 });
        await this.page.waitForTimeout(1000);
      } catch {
        // Button not visible, continue
      }
    }

    /**
     * Open the command palette using keyboard shortcut
     */
    async openCommandPalette(): Promise<void> {
      await this.jupyterLab.launcherTab.waitFor({ state: 'visible' });
      await this.jupyterLab.launcherTab.click({ position: { x: 10, y: 10 } });
      await this.page.waitForTimeout(500);
      const modifier = this.isMac ? 'Meta' : 'Control';
      await this.page.keyboard.press(`${modifier}+Shift+C`);
      await this.page.waitForTimeout(500);
      await this.jupyterLab.commandPalette.waitFor({ state: 'visible', timeout: 5000 });
    }

    /**
     * Open a new terminal in JupyterLab
     */
    async openTerminal(): Promise<void> {
      // Ensure we can interact with the terminal output
      await this.setTerminalScreenReaderModeOn();
      await this.closeAllTabs();

      await this.jupyterLab.launcherTabKey.waitFor({ state: 'visible', timeout: 10000 });
      await this.jupyterLab.launcherTabKey.click();
      await this.jupyterLab.newTerminalButton.click();
      await this.waitForTerminalPrompt();
    }

    /**
     * Wait for terminal to show the prompt
     */
    async waitForTerminalPrompt(): Promise<void> {
      for (let attempt = 0; attempt < 15; attempt++) {
        try {
          await this.jupyterLab.terminal.waitFor({ state: 'visible', timeout: 5000 });
          const terminalText = await this.jupyterLab.terminal.textContent();

          if (terminalText?.includes('$')) {
            await this.page.waitForTimeout(1000); // Prevent sending text too quickly
            break;
          }

          // If terminal shows '...' it hasn't loaded yet
          const launcherText = await this.jupyterLab.launcherTab.textContent();
          if (launcherText?.includes('...')) {
            await this.closeAllTabs();
            await this.jupyterLab.newTerminalButton.click();
          } else {
            // Set the prompt manually
            await this.jupyterLab.terminal.pressSequentially('export PS1="$ "');
            await this.jupyterLab.terminal.press('Enter');
            await this.page.waitForTimeout(1000);
          }
        } catch (error) {
          if (attempt === 14) {
            throw new Error('Terminal failed to load after 15 attempts. See: https://github.com/rstudio/rstudio-pro/issues/3673');
          }
        }
      }
    }

    /**
     * Enable terminal screen reader mode in advanced settings
     */
    async setTerminalScreenReaderModeOn(): Promise<void> {
      // Open Advanced Settings with Ctrl+, (Linux) or Command+, (Mac)
      await this.jupyterLab.launcherTab.click({ position: { x: 10, y: 10 } });
      await this.page.waitForTimeout(500);
      const modifier = this.isMac ? 'Meta' : 'Control';
      await this.page.keyboard.press(`${modifier}+,`);
      await this.page.waitForTimeout(500);
      await this.jupyterLab.settingsEditor.waitFor({ state: 'visible', timeout: 10000 });

      await this.jupyterLab.searchAdvancedSettings.click();
      await this.jupyterLab.searchAdvancedSettings.pressSequentially('Terminal');

      await this.jupyterLab.terminalSettingsButton.waitFor({ state: 'visible', timeout: 10000 });
      // Click twice to bring into centre focus
      await this.jupyterLab.terminalSettingsButton.click();
      await this.jupyterLab.terminalSettingsButton.click();

      // Check screen reader mode checkbox if not selected
      const screenReaderChecked = await this.jupyterLab.screenReaderModeCheckbox.isChecked();
      if (!screenReaderChecked) {
        await this.jupyterLab.screenReaderModeCheckbox.click();
      }

      // Check shutdown on close checkbox if not selected
      const shutdownChecked = await this.jupyterLab.shutDownOnCloseCheckbox.isChecked();
      if (!shutdownChecked) {
        await this.jupyterLab.shutDownOnCloseCheckbox.click();
      }
    }

    /**
     * Make sure the proxied servers list is visible
     */
    async makeSureProxiedListIsVisible(): Promise<void> {
      try {
        await this.jupyterLab.proxiedServersListHeader.waitFor({ state: 'visible', timeout: 5000 });
      } catch {
        await this.jupyterLab.positSidebarButton.click();
        await this.jupyterLab.proxiedServersListHeader.waitFor({ state: 'visible', timeout: 5000 });
      }
    }

    /**
     * Click the Posit home button to return to homepage
     */
    async clickPositHomeButton(): Promise<void> {
      await this.jupyterLab.positHomeButton.waitFor({ state: 'visible', timeout: 30000 });
      await this.jupyterLab.positHomeButton.click();

      try {
        await this.jupyterLab.positHomeButton.waitFor({ state: 'hidden', timeout: 30000 });
      } catch {
        // First click didn't take, try again
        await this.jupyterLab.positHomeButton.click();
        await this.jupyterLab.positHomeButton.waitFor({ state: 'hidden', timeout: 15000 });
      }
    }

    /**
     * Dismiss the connection error dialog if visible
     * @param waitFor - Time to wait before checking for dialog in milliseconds (default: 10000)
     */
    async dismissConnectionErrorDialogIfVisible(waitFor: number = 10000): Promise<void> {
      try {
        const dialogHeader = this.page.locator("//div[@class='lm-Widget p-Widget jp-Dialog-header']");
        await dialogHeader.waitFor({ state: 'visible', timeout: waitFor });

        const headerText = await dialogHeader.textContent();
        if (headerText?.includes('Connection Error')) {
          const dismissButton = this.page.locator("//div[@class='lm-Widget p-Widget jp-Dialog'] //button[@class='jp-Dialog-button jp-mod-accept jp-mod-styled']");
          await dismissButton.click();
          await dialogHeader.waitFor({ state: 'hidden' });
        }
      } catch {
        // Dialog not visible, continue
      }
    }
  }
