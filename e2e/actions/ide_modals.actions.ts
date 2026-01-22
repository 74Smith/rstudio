import { Page, expect } from '@playwright/test';
import { NewProjectWizard } from '../pages/ide_modals.page';
import { IDEActions } from './ide_base.actions';
import { JobsPage } from '../pages/jobs_page.page';
import { Modal } from '../pages/ide_modals.page';

export class NewProjectWizardActions {
  readonly page: Page;
  readonly newProjectWizard: NewProjectWizard;
  readonly ideActions: IDEActions;
  readonly jobsPane: JobsPage;
  readonly modal: Modal;

  constructor(page: Page) {
    this.page = page;
    this.newProjectWizard = new NewProjectWizard(page);
    this.ideActions = new IDEActions(page);
    this.jobsPane = new JobsPage(page);
    this.modal = new Modal(page);
  }

  async createProject(projectName: string, git: boolean = false, renv: boolean = false): Promise<void> {
    await expect(this.newProjectWizard.newDirectory).toBeVisible({ timeout: 30_000 });
    await this.newProjectWizard.newDirectory.click();
    await this.newProjectWizard.newProject.click();
    await this.newProjectWizard.projectName.pressSequentially(projectName);

    if (git && !(await this.newProjectWizard.gitCheckbox.isChecked())) {
      await this.newProjectWizard.gitCheckbox.check();
    }

    if (renv && !(await this.newProjectWizard.renvCheckbox.isChecked())) {
      await this.newProjectWizard.renvCheckbox.check();
    }

    await this.newProjectWizard.confirmCreate.click();

    await expect(this.ideActions.ide.rstudioContainer).not.toBeVisible({ timeout: 30_000 });
    await this.ideActions.waitForPageToLoad();
  }

  async installDepIfPrompted(maxTimeout: number): Promise<void> {
    try {
      // Wait for progress bar to appear
      await this.modal.progressBar.waitFor({ state: 'visible', timeout: 30000 });

      // Wait for progress bar to disappear
      await this.modal.progressBar.waitFor({ state: 'hidden', timeout: 120000 });

      // Wait for yes button to appear
      await this.modal.yesBtn.waitFor({ state: 'visible', timeout: 15000 });

      // Click on yes fails sometimes when clicked too fast
      await this.page.waitForTimeout(1000);

      await this.modal.yesBtn.click();

      // Wait for stop job button to appear
      await this.jobsPane.stopJobBtn.waitFor({ state: 'visible', timeout: 20000 });

      // Wait for stop job button to disappear
      await this.jobsPane.stopJobBtn.waitFor({ state: 'hidden', timeout: maxTimeout });

    } catch (error) {
      // Install anything you might need if prompted - silently continue if not prompted
    }
  }
}
