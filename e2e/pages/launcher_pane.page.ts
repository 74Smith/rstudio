import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';
import { Modal } from './ide_modals.page';

export class LauncherPane extends PageObject {
  public modal: Modal;
  public launcherTab: Locator;
  public panel: Locator;
  public viewAllJobsBtn: Locator;
  public startLauncherJob: Locator;
  public launcherJobModal: Locator;
  public launcherJob: Locator;
  public launcherJobOutput: Locator;
  public launcherJobOutputBackButton: Locator;
  public viewMoreDetailsLink: Locator;
  public auditJobIcon: Locator;
  public includeAuditDetails: Locator;

  constructor(page: Page) {
    super(page);
    this.modal = new Modal(page);
    this.launcherTab = page.locator('#rstudio_workbench_tab_workbench_jobs');
    this.panel = page.locator('#rstudio_workbench_panel_workbench_jobs');
    this.viewAllJobsBtn = page.locator('[title="View all Workbench jobs"]');
    this.startLauncherJob = page.locator('#rstudio_tb_startworkbenchjob');
    this.launcherJobModal = page.locator('div.gwt-DialogBox[aria-label="Run Script as Workbench Job"]');
    this.launcherJob = page.locator('[id*="rstudio_job_workbench_job_view"]');
    this.launcherJobOutput = page.locator('#rstudio_workbench_panel_workbench_jobs');
    this.launcherJobOutputBackButton = page.locator('button[aria-label="View all Workbench jobs"]');
    this.viewMoreDetailsLink = page.locator('//a[text()="View More Details"]');
    this.auditJobIcon = page.locator('img[alt="Audited Job"]');
    this.includeAuditDetails = page.locator('#rstudio_include_audit_details');
  }

  async clickJobWithText(jobName: string): Promise<void> {
    const locator = this.page.locator(`//*[@id='rstudio_workbench_panel_workbench_jobs']//div[contains(text(), '${jobName}')]`);

    await locator.waitFor({ state: 'visible', timeout: 10000 });
    await this.page.waitForTimeout(2000); // Needed to avoid errors
    await locator.click();
  }

  async getAvailableRVersions(): Promise<string[]> {
    await this.modal.environmentTab.click();
    await this.modal.rVersionSelectList.waitFor({ state: 'visible', timeout: 10000 });

    const options = await this.modal.rVersionSelectList.locator('option').allTextContents();
    return options.filter(opt => opt.trim() !== '');
  }

  async launchJobWithRVersion(
    fileName: string,
    version: string,
    includeAuditDetails: boolean = false
  ): Promise<void> {
    const { expect } = await import('@playwright/test');

    // Navigate to the launcher modal and confirm the job contains our file
    await this.launcherTab.click();
    await this.startLauncherJob.waitFor({ state: 'visible' });
    await this.page.waitForTimeout(1000); // click does not take if clicked too fast
    await this.startLauncherJob.click();

    await this.modal.jobName.waitFor({ state: 'visible', timeout: 20000 });
    const jobNameValue = await this.modal.jobName.inputValue();
    expect(jobNameValue).toBe(fileName);

    // Select a specific version
    if (version !== '') {
      await this.modal.environmentTab.click();
      await this.modal.rVersionSelectList.selectOption({ label: version });
      await expect(this.modal.rVersionSelectList).toContainText(version);
    }

    // Select the audit job icon if requested
    if (includeAuditDetails) {
      await this.includeAuditDetails.waitFor({ state: 'visible' });
      await this.includeAuditDetails.click();
      await expect(this.includeAuditDetails).toBeChecked();
    }

    // Run job
    await this.modal.confirmBtn.click();
  }
}
