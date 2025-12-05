import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';

export class IDE extends PageObject {
  public rstudioLogo: Locator;
  public rstudioContainer: Locator;
  public projectMenu: Locator;
  public dontSaveBtn: Locator;
  public saveBtn: Locator;
  public signOutBtn: Locator;
  public quitCurrentSessionBtn: Locator;
  public rstudioServerHomeBtn: Locator;
  public tabSet1: Locator;
  public tabSet2: Locator;
  public newRSessionBtn: Locator;
  public popupPanel: Locator;
  public sessionDialogPopup: Locator;
  public sessionDialogActionButton: Locator;
  public closingProjectToast: Locator;
  public projectMenuCloseProject: Locator;
  public quitRsessionModal: Locator;
  public saveWorkspaceModal: Locator;
  public requiredPackagesModal: Locator;
  public rVersionMenu: Locator;
  public rVersionMenuItems: Locator;
  public rVersionCheckedInMenu: Locator;
  public rVersionUnderCheckedVersionInMenu: Locator;
  public managedCredentialsBtn: Locator;

  constructor(page: Page) {
    super(page);

    this.rstudioLogo = page.locator('#rstudio_rstudio_logo');
    this.rstudioContainer = page.locator('#rstudio_container');
    this.projectMenu = page.locator('#rstudio_project_menubutton_toolbar');
    this.dontSaveBtn = page.locator('#rstudio_dlg_no');
    this.saveBtn = page.locator('#rstudio_dlg_yes');
    this.signOutBtn = page.locator("[title='Sign out']");
    this.quitCurrentSessionBtn = page.locator('#rstudio_tb_quitsession');
    this.rstudioServerHomeBtn = page.locator("button[title='Posit Workbench']");
    this.tabSet1 = page.locator('[aria-label="TabSet1"]');
    this.tabSet2 = page.locator('[aria-label="TabSet2"]');
    this.newRSessionBtn = page.locator('[aria-label="Open a new R session"]');
    this.popupPanel = page.locator('[class*=PopupPanel]');
    this.sessionDialogPopup = page.locator('[class*=DialogBox]');
    this.sessionDialogActionButton = page.locator('[class*=DialogBox] button');
    this.closingProjectToast = page.locator('//div[text()="Closing project..."]');
    this.projectMenuCloseProject = page.locator('#rstudio_label_close_project_command');
    this.quitRsessionModal = page.locator('div.gwt-DialogBox[aria-label="Quit R Session"]');
    this.saveWorkspaceModal = page.locator('div.gwt-DialogBox[aria-label="Save Current Workspace"]');
    this.requiredPackagesModal = page.locator('div.gwt-DialogBox[aria-label="Install Required Packages"]');
    this.rVersionMenu = page.locator('#rstudio_versions_popup_menu');
    this.rVersionMenuItems = page.locator('.rstudio_versions_popup_value');
    this.rVersionCheckedInMenu = page.locator('[class*=rstudio_versions_popup_checked]');
    this.rVersionUnderCheckedVersionInMenu = page.locator('//tr[child::*[contains(@class, "rstudio_versions_popup_checked")]]/following-sibling::*[1]//*[contains(@class,"rstudio_versions_popup_value")]');
    this.managedCredentialsBtn = page.locator('[title="Workbench-managed Credentials"]');
  }

}
