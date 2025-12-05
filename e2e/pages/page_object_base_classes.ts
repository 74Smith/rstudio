import { Page, Locator } from '@playwright/test';

export class PageSection {
  protected section: Locator;

  constructor(section: Locator) {
    this.section = section;
  }
}

export class PageObject {
  protected page: Page;

  constructor(page: Page) {
    this.page = page;
  }
}
