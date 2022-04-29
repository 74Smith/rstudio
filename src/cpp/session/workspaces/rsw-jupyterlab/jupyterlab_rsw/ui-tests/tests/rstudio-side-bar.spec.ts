/*
 * rstudio-side-bar.spec.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

import { test, expect } from '@playwright/test';
import { kQuartoApp } from '../../src/constants';

//import 
// selectors
const rstudio_sidebar_icon_selector = 'li[data-id="RStudio-Workbench-tab"]';
const rstudio_widget_selector = '.jp-RStudioWorkbenchWidget';

test.describe('RStudio side bar widget tests', () => {
  test.beforeEach(async ({ page }) => {
    await page.goto('/');
    await page.click(rstudio_sidebar_icon_selector);
  });

  test.afterEach(async ({ page }) => {
    await page.click('div .lm-MenuBar-itemLabel >> text=View');
    await page.click('text=Activate Command Palette');
    await page.fill(
      '[aria-label="Command Palette Section"] [placeholder="SEARCH"]',
      'Close All Tabs'
    );
    await page.keyboard.press('Enter');
    await page.keyboard.press('Enter');
  });

  test('RStudio Proxied Servers view should be present', async({ page }) => {
    expect(await page.waitForSelector(rstudio_widget_selector)).toBeTruthy();
    expect(await page.waitForSelector('header >> text="Proxied Servers"')).toBeTruthy();
  });

  test('Quarto server should appear in list', async({ page }) => {
    await page.click('div .lm-MenuBar-itemLabel >> text=View');
    await page.click('text=Activate Command Palette');
    await page.waitForSelector('[aria-label="Command Palette Section"]');

    await page.fill(
      '[aria-label="Command Palette Section"] [placeholder="SEARCH"]',
      'New Terminal'
    );
    await page.waitForSelector('textarea[aria-label="Terminal input"]');

    // hit enter a few times to guarantee the terminal is opened, the above call doesn't handle this properly
    await page.keyboard.press('Enter');
    await page.keyboard.press('Enter');
    await page.keyboard.press('Enter');
    
    await page.keyboard.type('cd ./ui-tests/resources; quarto preview ./basics-jupyter.ipynb');

    await page.keyboard.press('Enter');
    expect(await page.waitForSelector("text='resources - " + kQuartoApp + "'")).toBeTruthy();
  });

});

