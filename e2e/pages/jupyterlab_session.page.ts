import {Locator, Page} from '@playwright/test';

interface JupyterLabLocators {
    commandPalette: string;
    codeLineIn: string;
    runBtn: string;
    searchAdvancedSettings: string;
    positHomeCommandPaletteLink: string;
    jupyterLabExtension: string;
    positSidebarButton: string;
  }

  export class JupyterLab {
    readonly page: Page;
    private locators: JupyterLabLocators;

    // Element locators
    readonly commandPalette: Locator;
    readonly codeLineIn: Locator;
    readonly runBtn: Locator;
    readonly outputResult: Locator;
    readonly python3NotebookLauncherIcon: Locator;
    readonly launcherTab: Locator;
    readonly discardBtn: Locator;
    readonly settingsEditor: Locator;
    readonly searchAdvancedSettings: Locator;
    readonly terminalSettingsButton: Locator;
    readonly screenReaderModeCheckbox: Locator;
    readonly shutDownOnCloseCheckbox: Locator;
    readonly launcherTabKey: Locator;
    readonly newTerminalButton: Locator;
    readonly terminal: Locator;
    readonly positHomeButton: Locator;
    readonly proxiedServersListHeader: Locator;
    readonly positSidebarButton: Locator;
    readonly extensionManagerSideBar: Locator;
    readonly enableExtensionManager: Locator;
    readonly jupyterLabExtension: Locator;


    constructor(page: Page, jupyterlabVersion: '3' | '4' = '4') {
      this.page = page;

      // Version-specific locators
      const jup4Locators: JupyterLabLocators = {
        commandPalette: '//*[@id="command-palette"]/div',
        codeLineIn: '#jp-main-dock-panel .cm-line',
        runBtn: '[title*="Run this cell and advance"]',
        searchAdvancedSettings: '.jp-PluginList-wrapper > .jp-FilterBox',
        positHomeCommandPaletteLink: '[data-command="pwb_jupyterlab:return-home"]',
        jupyterLabExtension: "//div[@class='jp-extensionmanager-entry-name']/a[contains(text(), 'pwb-jupyterlab') or contains(text(), 'pwb_jupyterlab')]",
        positSidebarButton: "li[data-id='Posit-Workbench-tab']",
      };

      const jup3Locators: JupyterLabLocators = {
        commandPalette: '.p-CommandPalette-input',
        codeLineIn: '#jp-main-dock-panel .CodeMirror-line',
        runBtn: '[title*="Run the selected cells and advance"]',
        searchAdvancedSettings: 'input[placeholder*="Search"]',
        positHomeCommandPaletteLink: 'li[data-command="workbench_jupyterlab:return-home"]',
        jupyterLabExtension: "//div[@class='jp-extensionmanager-entry-name']/a[text()='workbench_jupyterlab']",
        positSidebarButton: "li[data-id='RStudio-Workbench-tab']",
      };

      // General locators (version-independent)
      const generalLocators = {
        settingsEditor: '#setting-editor',
        launcherTab: '#main #jp-main-dock-panel',
        launcherTabKey: "li[data-id*='launcher']",
        python3NotebookLauncherIcon: "[data-category='Notebook'][title*='Python 3']",
        python3ConsoleLauncherIcon: "[data-category='Console'][title*='Python 3']",
        outputResult: '#jp-main-dock-panel .jp-OutputArea-output',
        discardBtn: 'button.jp-mod-warn',
        positHomeButton: '#rsw-icon',
        proxiedAppLink: "[id*='server_component_']",
        proxiedServersListHeader: "[id='title_component_Proxied_Servers']",
        newTerminalButton: "[data-category='Other'][title='Start a new terminal session']",
        tabCloseIcon: '.lm-TabBar-tabCloseIcon',
        terminal: '.terminal',
      };

      // Merge locators based on version
      this.locators = jupyterlabVersion === '3'
        ? { ...generalLocators, ...jup3Locators } as any
        : { ...generalLocators, ...jup4Locators } as any;

      // Initialize locators
      this.commandPalette = this.page.locator(this.locators.commandPalette);
      this.codeLineIn = this.page.locator(this.locators.codeLineIn);
      this.runBtn = this.page.locator(this.locators.runBtn);
      this.outputResult = this.page.locator(generalLocators.outputResult);
      this.python3NotebookLauncherIcon = this.page.locator(generalLocators.python3NotebookLauncherIcon).first();
      this.launcherTab = this.page.locator(generalLocators.launcherTab);
      this.discardBtn = this.page.locator(generalLocators.discardBtn);
      this.settingsEditor = this.page.locator(generalLocators.settingsEditor);
      this.searchAdvancedSettings = this.page.locator(this.locators.searchAdvancedSettings).first();
      this.terminalSettingsButton = this.page.locator("div[title*='Terminal settings']");
      this.screenReaderModeCheckbox = this.page.locator("[id='jp-SettingsEditor-@jupyterlab/terminal-extension:plugin_screenReaderMode']");
      this.shutDownOnCloseCheckbox = this.page.locator("[id='jp-SettingsEditor-@jupyterlab/terminal-extension:plugin_shutdownOnClose']");
      this.launcherTabKey = this.page.locator(generalLocators.launcherTabKey);
      this.newTerminalButton = this.page.locator(generalLocators.newTerminalButton);
      this.terminal = this.page.locator(generalLocators.terminal);
      this.positHomeButton = this.page.locator(generalLocators.positHomeButton);
      this.proxiedServersListHeader = this.page.locator(generalLocators.proxiedServersListHeader);
      this.positSidebarButton = this.page.locator(this.locators.positSidebarButton);
      this.extensionManagerSideBar = this.page.locator("li[title='Extension Manager']");
      this.enableExtensionManager = this.page.locator("[class*='jp-extensionmanager-disclaimer-enable']");
      this.jupyterLabExtension = this.page.locator(this.locators.jupyterLabExtension);
    }
}
