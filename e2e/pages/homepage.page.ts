import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';
import { IDE } from './ide_base.page';

class PageSection {
  constructor(protected section: Locator) {}
}

class NewSessionDialog extends PageSection {
  title: Locator;
  rstudioProTab: Locator;
  sessionNameInput: Locator;
  joinSessionCheckbox: Locator;
  cpuInput: Locator;
  memoryInput: Locator;
  cluster: Locator;
  launchButton: Locator;

  constructor(section: Locator) {
    super(section);
    this.title = this.section.locator("[data-slot='dialog-title']");
    this.rstudioProTab = this.section.getByRole("tab", { name: "RStudio Pro" });
    this.sessionNameInput = this.section.getByRole("textbox", { name: "Session Name" });
    this.joinSessionCheckbox = this.section.locator("#modal-auto-join-button");
    this.cpuInput = this.section.getByRole("spinbutton", { name: "CPUs" });
    this.memoryInput = this.section.getByRole("spinbutton", { name: "Memory" });
    this.cluster = this.section.getByRole("combobox", { name: "Cluster" });
    this.launchButton = this.section.getByRole("button", { name: "Launch" });
  }

  ideTabByName(ideName: string): Locator {
    return this.section.getByRole("tab", { name: ideName });
  }

  clusterOption(option: string): Locator {
    return this.section.getByRole("option", { name: option });
  }

  resourceProfileOption(option: string): Locator {
    return this.section.getByRole("option", { name: option, exact: true });
  }

  async clickIdeTabByName(ideName: string): Promise<void> {
    await this.ideTabByName(ideName).click();
  }
}

export class Homepage extends PageObject {
  public ide: IDE;
  readonly positWorkbenchLogo: Locator;
  readonly currentUser: Locator;
  readonly noProjects: Locator;
  readonly projectsTab: Locator;
  readonly jobsTab: Locator;
  readonly newSessionButton: Locator;
  readonly newSessionButtonOnEmptyState: Locator;
  readonly quitButton: Locator;
  readonly suspendButton: Locator;
  readonly footerPositLink: Locator;
  readonly checkbox: Locator;
  readonly newSessionDialog: NewSessionDialog;
  readonly deleteProjBtn: Locator;
  public homepageHeader: Locator;
  public managedCredentialsBtn: Locator;
  public signOutBtn: Locator;
  public switchToLegacyHomepageBtn: Locator;
  public switchToNewHomepageBtn: Locator;
  public oldSignOutButton: Locator;
  public homepageSettingsBtn: Locator;
  public homepageView: Locator;
  public sessionList: Locator;
  public topSession: Locator;
  public topSessionElement: Locator;
  public topSessionLink: Locator;
  public newSession: Locator;
  public newProjectBtn: Locator;
  public openProjectBtn: Locator;
  public projectList: Locator;
  public publishedSection: Locator;
  public newProjectButton: Locator;
  public newSessionBtn: Locator;
  public suspendAll: Locator;
  public quitLatestSession: Locator;
  public forceQuit: Locator;
  public sessionInfoTable: Locator;
  public confirmQuit: Locator;
  public confirmForceQuit: Locator;
  public quitVSCSessionButton: Locator;
  public sessionInfoBtn: Locator;
  public renameBtn: Locator;
  public suspendBtn: Locator;
  public sessionTabBtn: Locator;
  public launcherTab: Locator;
  public detailsLink: Locator;
  public okBtnSessionInfo: Locator;
  public tabContent: Locator;
  public openSessionDesktopLink: Locator;
  public sessionNameField: Locator;
  public newSessionModal: Locator;
  public launcherUI: Locator;
  public launchButton: Locator;
  public startSessionButtonDisabled: Locator;
  public cancelSessionButton: Locator;
  public clusterDropdown: Locator;
  public resourceProfile: Locator;
  public workbenchIDESelector: Locator;
  public autoJoinCheckbox: Locator;
  public sessionNameInput: Locator;
  public jupyterLabIcon: Locator;
  public rStudioProIcon: Locator;
  public vsCodeIcon: Locator;
  public positronProIcon: Locator;
  public cpusInput: Locator;
  public cpuRequest: Locator;
  public memoryInput: Locator;
  public memoryRequest: Locator;
  public queueDropdown: Locator;
  public imageDropdown: Locator;
  public imageEditButton: Locator;
  public databricksDropdown: Locator;
  public databricksWorkspace: Locator;
  public databricksSignInError: Locator;
  public selectAWSCredBtn: Locator;
  public selectDatabricksCredBtn: Locator;
  public editCredentials: Locator;
  public quitAllBtn: Locator;
  public sessionDetailsDialogHeader: Locator;
  public sessionDetailsDialog: Locator;
  public editSessionNameField: Locator;


  constructor(page: Page) {
    super(page);
    this.ide = new IDE(page);

    this.positWorkbenchLogo = this.page.locator("#posit-logo");
    this.homepageHeader = page.locator('[aria-label="Workbench projects"]');
    this.currentUser = page.locator('#current-user');
    this.noProjects = this.page.getByText("No projects");
    this.managedCredentialsBtn = this.page.getByRole('link', { name: 'Managed Credentials' });
    this.signOutBtn = page.locator('form[action*=sign-out]');
    this.switchToLegacyHomepageBtn = this.page.getByRole('button', { name: 'Switch to Legacy Homepage' });
    this.switchToNewHomepageBtn = page.getByRole('link', { name: 'Switch to new homepage' });
    this.oldSignOutButton = page.locator('#signOutBtn');
    this.homepageSettingsBtn = page.locator('//a[text()=" Settings"]');
    this.projectsTab = this.page.getByRole("link", { name: "Projects", exact: true });
    this.jobsTab = this.page.getByRole("link", { name: "Jobs", exact: true });
    this.homepageView = page.locator('body #app');
    this.sessionList = page.locator('#sessionsList');
    this.topSession = page.locator('tbody > tr:first-of-type');
    this.topSessionElement = page.locator('div[class="itemDetails"]');
    this.topSessionLink = page.locator('tbody > tr:first-of-type > td:nth-of-type(3) div div a');
    this.newSession = page.locator('//*[@class="itemHeader"]/*[text()="New Session"]');
    this.newProjectBtn = page.locator('#newProjectBtn');
    this.openProjectBtn = page.locator('#openProjectBtn');
    this.projectList = page.locator('#projectsList');
    this.checkbox = this.page.getByRole("checkbox");
    this.publishedSection = page.locator('#publishedList');
    this.newProjectButton = page.locator('#projectIcon');
    this.newSessionBtn = page.getByRole('button', { name: 'New Session' }).first();
    this.newSessionButton = this.page.getByRole("button", { name: "New Session" }).first();
    this.newSessionButtonOnEmptyState = this.page.getByRole("button", { name: "New Session" }).nth(1);
    this.suspendAll = page.locator('#suspendAllBtn');
    this.quitButton = this.page.getByRole("button", { name: "Quit" });
    this.suspendButton = this.page.getByRole("button", { name: "Suspend" });
    this.quitLatestSession = page.locator('//*[@id="sessionsList"]/div[2]/div[1]/div[2]/div[1]/div/button[4]/span');
    this.forceQuit = page.getByTestId('force-quit-session-button');
    this.sessionInfoTable = page.locator('table[class="session-details"]');
    this.confirmQuit = page.locator('#modalOkBtn');
    this.confirmForceQuit = page.getByTestId('confirm-force-quit-button');
    this.quitVSCSessionButton = page.locator('//*[@aria-label="Quit VS Code Session"]');
    this.sessionInfoBtn = page.locator('[aria-label*="Info"]');
    this.renameBtn = page.locator('[aria-label*="Rename"]');
    this.suspendBtn = page.locator('[aria-label*="Suspend"]');
    this.sessionTabBtn = page.locator("[id*='tab-session']");
    this.launcherTab = page.locator("[id*='tab-launcher']");
    this.detailsLink = page.locator("button[title^='Job details']");
    this.okBtnSessionInfo = page.locator('#sessionInfoOkBtn');
    this.tabContent = page.locator('.tab-content');
    this.openSessionDesktopLink = page.locator('[href*="download_session/"]');
    this.sessionNameField = page.locator('[id*="label_session_name"]');
    this.editSessionNameField = page.locator('[data-testid*=sessionName] input');
    this.footerPositLink = this.page.getByRole("link", { name: "Posit Workbench" });
    this.deleteProjBtn = page.getByRole('button', { name: 'Remove' });
    this.newSessionModal = page.locator('.rstudio-modal');
    this.launcherUI = page.locator('#launcher-ui');
    this.launchButton = page.locator("//button[text()='Launch']");
    this.startSessionButtonDisabled = page.locator('#modalOkBtn.disabled');
    this.cancelSessionButton = page.locator('#modalCancelBtn');
    this.clusterDropdown = page.locator('#rstudio_label_cluster');
    this.resourceProfile = page.locator('#rstudio_label_resource_profile');
    this.workbenchIDESelector = page.locator('[class="workbench-selection"]');
    this.autoJoinCheckbox = page.locator('#modal-auto-join-button');
    this.sessionNameInput = page.locator('input#rstudio_label_session_name');
    this.jupyterLabIcon = page.locator('.rstudio-modal [title="New JupyterLab session"]');
    this.rStudioProIcon = page.locator('[id*=trigger-RStudio]');
    this.vsCodeIcon = page.locator('.rstudio-modal [title="New VS Code session"]');
    this.positronProIcon = page.locator('//button[@aria-label="New Positron Pro session"]//div[text()="Preview"]');
    this.cpusInput = page.locator('#rstudio_label_cpus');
    this.cpuRequest = page.locator('#rstudio_label_cpu_request');
    this.memoryInput = page.locator('#rstudio_group_memory input');
    this.memoryRequest = page.locator('#rstudio_label_memory_request');
    this.queueDropdown = page.locator('#rstudio_label_queue');
    this.imageDropdown = page.locator('#rstudio_label_image');
    this.imageEditButton = page.locator('#rstudio_group_image button');
    this.databricksDropdown = page.locator('#rstudio_group_databricks_workspace #rstudio_label_databricks_workspace');
    this.databricksWorkspace = page.locator('#rstudio_group_databricks_workspace');
    this.databricksSignInError = page.locator("#rstudio_group_databricks_workspace [class*='error']");
    this.selectAWSCredBtn = page.locator('#aws-credential-selection');
    this.selectDatabricksCredBtn = page.locator('#databricks-credential-selection');
    this.editCredentials = page.locator('#rstudio_label_session_credentials > button');
    this.quitAllBtn = page.getByRole('button', { name: 'Quit All' });
    this.sessionDetailsDialogHeader = page.locator("[data-slot='dialog-title']");
    this.sessionDetailsDialog = page.locator("[class*='modal-dialog']");
    this.newSessionDialog = new NewSessionDialog(this.page.getByRole("dialog"));
  }

  session_link_by_name(sessionName: string): Locator {
    return this.page.locator(`a[title='${sessionName}']`);
  }

  sessionStatusBySessionName(sessionName: string): Locator {
    return this.page.locator(`//*[text()="${sessionName}"]//..//..//..//..//td[8]//div`);
  }

  sessionName(sessionName: string): Locator {
    return this.page.getByText(sessionName);
  }

  getIDEForNewSessionElement(sessionType: string): Locator {
    const selector = `[id*='trigger-${sessionType}']`;
    return this.page.locator(selector);
  }

  sessionByNameText(sessionName: string): Locator {
    return this.page.getByText(sessionName, { exact: true });
  }

  sessionByNameLink(sessionName: string): Locator {
    return this.page.getByRole('link', { name: sessionName, exact: true });
  }

  checkboxBySessionName(sessionName: string): Locator {
    return this.page.locator(`//td[contains(text(),'${sessionName}')]/preceding-sibling::td//input[@type='checkbox']`);
  }

  sessionDetailsBtnBySessionName(sessionName: string): Locator {
    return this.page.locator(`//a[contains(text(), '${sessionName}')]//..//..//..//..//td[contains(@data-testid, "cell-actions")]/button`);
  }

  sessionNameEditBtn(sessionName: string): Locator {
    return this.page.locator(`[aria-label*='${sessionName}'] button[aria-label='Rename session']`);
  }
}

export { NewSessionDialog };
