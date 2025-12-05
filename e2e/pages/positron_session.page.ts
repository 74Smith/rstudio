import { Page, Locator } from '@playwright/test';
import { VSCode } from './vscode_session.page';

export class Positron extends VSCode {
  public searchBar: Locator;
  public interpreterGroups: Locator;
  public sessionSelector: Locator;
  public newInterpreterSession: Locator;
  public positronStartingUp: Locator;
  public startSessionInput: Locator;
  public pythonInterpreterShowAllVersions: Locator;
  public rInterpreterShowAllVersions: Locator;
  public runSourceBtn: Locator;
  public runPyInConsoleBtn: Locator;
  public consoleOutputR: Locator;
  public consoleOutputPy: Locator;
  public consoleWorkingDirectory: Locator;
  public closePanelBtn: Locator;
  public selectPyProject: Locator;
  public selectRProject: Locator;
  public selectJupyterProject: Locator;
  public nextBtn: Locator;
  public createBtn: Locator;
  public waitBtn: Locator;
  public createInCurrentWindowBtn: Locator;
  public setProjectNameInput: Locator;
  public currentWorkingFolder: Locator;
  public positPublisherBtn: Locator;
  public compareSettingsBtn: Locator;
  public acceptBtn: Locator;
  public positronAssistantEnableLabel: Locator;
  public positronAssistantEnableValue: Locator;
  public positronAssistantDefaultModelsLabel: Locator;
  public positronAssistantDefaultModelsValue: Locator;
  public positronAssistantProviderTimeoutLabel: Locator;
  public positronAssistantProviderTimeoutValue: Locator;
  public enforcedSettingsErrorNotification: Locator;
  public plotsPane: Locator;
  public previewIFrame: Locator;
  public plotlyPlotsPane: Locator;

  constructor(page: Page) {
    super(page);

    this.searchBar = page.locator('.top-action-bar-command-center');
    this.interpreterGroups = page.locator('div.interpreter-groups');
    this.sessionSelector = page.locator('.positron-button.action-bar-button.border');
    this.newInterpreterSession = page.locator("[aria-label*='New Interpreter Session']");
    this.positronStartingUp = page.locator('.initializing');
    this.startSessionInput = page.locator('.quick-input-box input');
    this.pythonInterpreterShowAllVersions = page.locator("div.interpreter-group:has(div[title*='python']) .codicon-positron-more-options");
    this.rInterpreterShowAllVersions = page.locator("div.interpreter-group:has(div[title*='R']) .codicon-positron-more-options");
    this.runSourceBtn = page.locator("[aria-label='Source R File']");
    this.runPyInConsoleBtn = page.locator("[aria-label='Run Python File in Console']");
    this.runBtnDropdown = page.locator("[aria-label*='Run or Debug']");
    this.consoleOutputR = page.locator("[data-testid*='console-r']");
    this.consoleOutputPy = page.locator("[data-testid*='console-py']");
    this.consoleWorkingDirectory = page.locator("[aria-label='Current Working Directory']");
    this.closePanelBtn = page.locator('.codicon-panel-close');
    this.selectPyProject = page.locator("[id = 'Python Project']");
    this.selectRProject = page.locator("[id = 'R Project']");
    this.selectJupyterProject = page.locator("[id = 'Jupyter Notebook']");
    this.nextBtn = page.locator("//button[@class='positron-button action-bar-button default' and text()='Next']");
    this.createBtn = page.locator("//button[@class='positron-button action-bar-button default' and text()='Create']");
    this.waitBtn = page.locator("//button[contains(@class, 'positron-button') and text()='Wait']");
    this.createInCurrentWindowBtn = page.locator("//button[@class='positron-button button action-bar-button' and text()='Current Window']");
    this.setProjectNameInput = page.locator('.label input');
    this.currentWorkingFolder = page.locator("[id='top-action-bar-current-working-folder']");
    this.positPublisherBtn = page.locator("[aria-label*='Posit Publisher'].positron-button.action-bar-button");
    this.compareSettingsBtn = page.locator("//*[text()='Compare settings']");
    this.acceptBtn = page.locator("//*[text()='Accept']");
    this.positronAssistantEnableLabel = page.locator("[data-key='positron.assistant.enable']");
    this.positronAssistantEnableValue = page.locator("[aria-label='positron.assistant.enable']");
    this.positronAssistantDefaultModelsLabel = page.locator("[data-key='positron.assistant.defaultModels']");
    this.positronAssistantDefaultModelsValue = page.locator("[aria-label='positron.assistant.defaultModels']");
    this.positronAssistantProviderTimeoutLabel = page.locator("[data-key='positron.assistant.providerTimeout']");
    this.positronAssistantProviderTimeoutValue = page.locator("[aria-label='positron.assistant.providerTimeout']");
    this.enforcedSettingsErrorNotification = page.locator("[class='notifications-list-container']>[aria-label*='configured in system policy']");
    this.plotsPane = page.locator("[class='positron-plots-container']");
    this.previewIFrame = page.locator('#preview-iframe');
    this.plotlyPlotsPane = page.locator("[class='plot-container plotly']");
  }

}
