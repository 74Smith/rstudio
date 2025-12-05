import { Page, expect } from '@playwright/test';
import { NewProjectWizard } from '../pages/ide_modals.page';
import { IDEActions } from './ide_base.actions';

export class NewProjectWizardActions {
  readonly page: Page;
  readonly newProjectWizard: NewProjectWizard;
  readonly ideActions: IDEActions;

  constructor(page: Page) {
    this.page = page;
    this.newProjectWizard = new NewProjectWizard(page);
    this.ideActions = new IDEActions(page);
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
}
