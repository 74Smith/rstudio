import { Page, Locator, expect } from '@playwright/test';

export class JobsPage {
    readonly stopJobBtn: Locator;

    constructor(page: Page) {
        this.stopJobBtn = page.locator("[aria-label='Background Jobs Tab'] [title='Stop background job']");
    }
}
