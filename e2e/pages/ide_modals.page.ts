import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';
import { IDE } from './ide_base.page';

export class Modal extends PageObject {
  public ide: IDE;
  public dialog: Locator;
  public firstInput: Locator;
  public primaryBtn: Locator;
  public primaryBtnFooter: Locator;
  public body: Locator;
  public nextBtn: Locator;
  public previousBtn: Locator;
  public cancelBtn: Locator;
  public applyBtn: Locator;
  public confirmBtn: Locator;
  public noBtn: Locator;
  public yesBtn: Locator;
  public cancelOpenBtn: Locator;
  public cancelChooseBtn: Locator;
  public cancelSave: Locator;
  public fileDialogNamePrompt: Locator;
  public fileInput: Locator;
  public saveBtn: Locator;
  public updatePackagesModal: Locator;
  public newRSessionModal: Locator;
  public progressBar: Locator;
  public shinyAppName: Locator;
  public openFileModal: Locator;
  public openFileBtn: Locator;
  public firstFocus: Locator;
  public lastFocus: Locator;
  public createEmptyDocBtn: Locator;
  public busySpinner: Locator;
  public selectAllBtn: Locator;
  public memoryTableTitle: Locator;
  public memoryTable: Locator;
  public rMarkdownModal: Locator;
  public templateOption: Locator;
  public templateList: Locator;
  public jobName: Locator;
  public cluster: Locator;
  public image: Locator;
  public showList: Locator;
  public launcherOptionsTab: Locator;
  public environmentTab: Locator;
  public rVersionSelectList: Locator;
  public pathToRHome: Locator;
  public goToFileFunctionModal: Locator;
  public quartoTitle: Locator;
  public gitHubModal: Locator;
  public globalOptionsOkBtn: Locator;

  constructor(page: Page) {
    super(page);
    this.ide = new IDE(page);

    this.dialog = page.locator("[class*='ModalDialog']");
    this.firstInput = page.locator("[class*='modal'] input");
    this.primaryBtn = page.locator('.modal-dialog .btn-primary');
    this.primaryBtnFooter = page.locator('.modal-footer .btn-primary');
    this.body = page.locator('.modal-body');
    this.nextBtn = page.locator('#rstudio_next');
    this.previousBtn = page.locator('#rstudio_previous');
    this.cancelBtn = page.locator('#rstudio_dlg_cancel');
    this.applyBtn = page.locator('#rstudio_dlg_apply');
    this.confirmBtn = page.locator('#rstudio_dlg_ok');
    this.noBtn = page.locator('#rstudio_dlg_no');
    this.yesBtn = page.locator('#rstudio_dlg_yes');
    this.cancelOpenBtn = page.locator('#rstudio_file_cancel_open');
    this.cancelChooseBtn = page.locator('#rstudio_file_cancel_choose');
    this.cancelSave = page.locator('#rstudio_file_cancel_save');
    this.fileDialogNamePrompt = page.locator('#file_dialog_name_prompt');
    this.fileInput = page.locator('xpath=//input[@type="file"]');
    this.saveBtn = page.locator('#rstudio_file_accept_save');
    this.updatePackagesModal = page.locator("div.gwt-DialogBox[aria-label='Updating Loaded Packages']");
    this.newRSessionModal = page.locator("div.gwt-DialogBox[aria-label='New R Session']");
    this.progressBar = page.locator("[alt='Spinner']");
    this.shinyAppName = page.locator('#rstudio_new_shiny_app_name');
    this.openFileModal = page.locator("div.gwt-DialogBox[aria-label='Open File']");
    this.openFileBtn = page.locator('#rstudio_file_accept_open');
    this.firstFocus = page.locator("[class*='modal_first_focus']");
    this.lastFocus = page.locator("[class*='modal_last_focus']");
    this.createEmptyDocBtn = page.locator('#rstudio_empty_doc');
    this.busySpinner = page.locator('[class*="Modal"] [aria-label="Busy"]');
    this.selectAllBtn = page.locator('#rstudio_select_all');
    this.memoryTableTitle = page.locator('#rstudio_memory_table_title');
    this.memoryTable = page.locator('#rstudio_memory_usage_table');
    this.rMarkdownModal = page.locator("div.gwt-DialogBox[aria-label='New R Markdown']");
    this.templateOption = page.locator("xpath=//span[contains(.,'From Template')]");
    this.templateList = page.locator('#rstudio_new_rmd_template');
    this.jobName = page.locator('#rstudio_label_job_name');
    this.cluster = page.locator('#rstudio_label_cluster');
    this.image = page.locator('#rstudio_label_image');
    this.showList = page.locator('#rstudio_label_image + a');
    this.launcherOptionsTab = page.locator('#rstudio_job_launcher_pro_options_tab');
    this.environmentTab = page.locator('#rstudio_job_launcher_pro_environment_tab');
    this.rVersionSelectList = page.locator('#rstudio_select_list_box_r_ver_job_launcher');
    this.pathToRHome = page.locator('#rstudio_tbb_text_job_launcher_pro_r_home');
    this.goToFileFunctionModal = page.locator('#rstudio_code_search_widget_0');
    this.quartoTitle = page.locator('#rstudio_new_rmd_title');
    this.gitHubModal = page.locator("[class*='ModalDialog'][aria-label*='GitHub']");
    this.globalOptionsOkBtn = page.locator('#rstudio_preferences_confirm');
  }

  async saveFile(fileName: string): Promise<void> {
    await this.fileDialogNamePrompt.waitFor({ state: 'visible', timeout: 10000 });
    await this.fileDialogNamePrompt.fill(fileName);

    // Verify the value matches the desired file name
    for (let i = 0; i < 5; i++) {
      const currentFileName = await this.fileDialogNamePrompt.inputValue();
      if (currentFileName === fileName) {
        // The value matches the desired file name
        await this.page.waitForTimeout(500); // saving too quick the file name does not get set fully
        break;
      }
      await this.page.waitForTimeout(500);
    }

    await this.busySpinner.waitFor({ state: 'hidden', timeout: 10000 });
    await this.saveBtn.click();
  }

  async clickYesBtnIfVisible(timeout: number = 10000): Promise<void> {
    try {
      await this.yesBtn.waitFor({ state: 'visible', timeout });
      await this.yesBtn.click();
    } catch {
      // Button not visible, do nothing
    }
  }

  async clickConfirmBtnIfVisible(timeout: number): Promise<void> {
    try {
      await this.confirmBtn.waitFor({ state: 'visible', timeout });
      await this.page.waitForTimeout(1000); // Click on confirm fails sometimes when clicked too fast
      await this.confirmBtn.click();
    } catch {
      // Button not visible, do nothing
    }
  }
}

export class NewProjectWizard extends Modal {
  public newProjectPopup: Locator;
  public newDirectory: Locator;
  public verControlDir: Locator;
  public gitWizardLink: Locator;
  public newProject: Locator;
  public quartoProjectLabel: Locator;
  public quartoProjDirName: Locator;
  public newRPkgProject: Locator;
  public confirmCreate: Locator;
  public newProjectType: Locator;
  public rPkgProjectName: Locator;
  public repositoryUrl: Locator;
  public dirName: Locator;
  public browseBtn: Locator;
  public projDirName: Locator;
  public projectName: Locator;
  public gitCheckbox: Locator;
  public renvCheckbox: Locator;
  public newShinyApp: Locator;
  public shinyAppDirectory: Locator;
  public newQuartoWebsite: Locator;
  public quartoWebsiteDirectory: Locator;

  constructor(page: Page) {
    super(page);

    this.newProjectPopup = page.locator("div.gwt-DialogBox[aria-label='New Project Wizard']");
    this.newDirectory = page.locator('#rstudio_label_new_directory_wizard_page');
    this.verControlDir = page.locator('#rstudio_label_version_control_wizard_page');
    this.gitWizardLink = page.locator('#rstudio_label_git_wizard_page');
    this.newProject = page.locator('#rstudio_label_new_project_wizard_page');
    this.quartoProjectLabel = page.locator('#rstudio_label_quarto_project_wizard_page');
    this.quartoProjDirName = page.locator('#rstudio_quarto_project_directory_name');
    this.newRPkgProject = page.locator('#rstudio_label_r_package_wizard_page');
    this.confirmCreate = page.locator('#rstudio_label_create_project_wizard_confirm');
    this.newProjectType = page.locator('.gwt-Label.GKCVHE1CG3');
    this.rPkgProjectName = page.locator("xpath=//*[contains(text(), 'Package name:')]/../../..//input");
    this.repositoryUrl = page.locator("xpath=//*[contains(text(), 'Repository')]/../../..//input");
    this.dirName = page.locator("xpath=//*[contains(text(), 'Repository')]/../../..//input");
    this.browseBtn = page.locator('#rstudio_tbb_button_project_repo_dir');
    this.projDirName = page.locator("xpath=//*[contains(text(), 'Project directory name')]/following-sibling::input");
    this.projectName = page.locator('#rstudio_new_project_directory_name');
    this.gitCheckbox = page.locator('#rstudio_new_project_git_repo input');
    this.renvCheckbox = page.locator('#rstudio_new_project_use_renv input');
    this.newShinyApp = page.locator('#rstudio_label_shiny_application_wizard_page');
    this.shinyAppDirectory = page.locator('#rstudio_shiny_application_directory_name');
    this.newQuartoWebsite = page.locator('#rstudio_label_quarto_website_wizard_page');
    this.quartoWebsiteDirectory = page.locator('#rstudio_quarto_website_directory_name');
  }

}
