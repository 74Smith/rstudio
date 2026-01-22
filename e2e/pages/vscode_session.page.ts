import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';

export class VSCode extends PageObject {
  public modalTrustCheckbox: Locator;
  public modalYesTrustBtn: Locator;
  public positWorkbenchBtn: Locator;
  public positMenuBarIcon: Locator;
  public proxiedAppLink: Locator;
  public proxiedServersList: Locator;
  public proxiedServersListHeader: Locator;
  public stopAppBtn: Locator;
  public modalDialogStopBtn: Locator;
  public modalCloseDialogBtn: Locator;
  public closeDialogBtn: Locator;
  public terminalTab: Locator;
  public terminal: Locator;
  public terminalOutput: Locator;
  public statusProblems: Locator;
  public openFileOrFolderInput: Locator;
  public sessionDialogPopup: Locator;
  public sessionDialogActionButton: Locator;

  constructor(page: Page) {
    super(page);

    this.modalTrustCheckbox = page.locator("[class*='dialog-modal'] [role='checkbox']");
    this.modalYesTrustBtn = page.locator("//*[contains(text(), 'Yes,')]");
    this.positWorkbenchBtn = page.locator("[id='rstudio.rstudio-workbench']");
    this.positMenuBarIcon = page.locator("a[aria-label='Posit Workbench']");
    this.proxiedAppLink = page.locator('[aria-label^="Open link for proxied server"] .monaco-icon-label-container a');
    this.proxiedServersList = page.locator("[class*='tree-view']");
    this.proxiedServersListHeader = page.locator('[aria-label="Proxied Servers Section"]');
    this.stopAppBtn = page.locator("[id*='rstudio-workbench'] [aria-label='Stop']");
    this.modalDialogStopBtn = page.locator("//div[@class='dialog-buttons']/a[text()='Stop']");
    this.modalCloseDialogBtn = page.locator("[aria-label='Close Dialog']");
    this.closeDialogBtn = page.locator("[title='Close Dialog']");
    this.terminalTab = page.locator("a[aria-label*='Terminal']");
    this.terminal = page.locator('#terminal');
    this.terminalOutput = page.locator('.terminal-wrapper.active');
    this.statusProblems = page.locator("//*[@id='status.problems']");
    this.openFileOrFolderInput = page.locator('.quick-input-box input');
    this.sessionDialogPopup = page.locator("[id='rs_session_dialog']");
    this.sessionDialogActionButton = page.locator("[id='rs_action_button']");
  }
}
