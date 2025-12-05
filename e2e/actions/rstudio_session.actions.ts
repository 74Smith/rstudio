import { Page, expect } from '@playwright/test';
import {Homepage} from '../pages/homepage.page';
import { RStudioSessionPage } from '../pages/rstudio_session.page';

export class RStudioSessionActions {
    readonly page: Page;
    readonly homepage: Homepage;
    readonly rstudioSessionPage: RStudioSessionPage;

    constructor(page: Page) {
        this.page = page;
        this.homepage =  new Homepage(page);
        this.rstudioSessionPage = new RStudioSessionPage(page);
    }

    async clickOnSessionLinkFromHomepage(sessionName: string): Promise<void> {
        const sessionLink = this.page.getByRole("link", { name: sessionName });
        await expect(sessionLink).toBeVisible();
        await sessionLink.click();
        await expect(this.rstudioSessionPage.rstudio_logo).toBeVisible();
        await expect(this.rstudioSessionPage.console_outpout).toBeVisible();
        await expect(this.rstudioSessionPage.workbench_panel_environment).toBeVisible();
        await expect(this.rstudioSessionPage.tab_set_pane).toBeVisible();
    }
}
