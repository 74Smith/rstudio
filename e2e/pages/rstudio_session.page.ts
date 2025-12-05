import {Locator, Page} from '@playwright/test';

export class RStudioSessionPage {
    readonly page: Page;
    readonly rstudio_logo: Locator;
    readonly console_outpout: Locator;
    readonly workbench_panel_environment: Locator;
    readonly tab_set_pane: Locator;

    constructor(page: Page) {
        this.page = page;
        this.rstudio_logo = page.locator('#rstudio_rstudio_logo');
        this.console_outpout = page.locator('#rstudio_console_output');
        this.workbench_panel_environment = page.locator('#rstudio_workbench_panel_environment');
        this.tab_set_pane = page.locator('#rstudio_TabSet2_pane');
    }
}
