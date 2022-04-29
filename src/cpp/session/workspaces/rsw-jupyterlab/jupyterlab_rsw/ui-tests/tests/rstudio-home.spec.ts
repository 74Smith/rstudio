/*
 * rstudio-home.spec.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

import { test, expect } from '@playwright/test';

test.describe('RStudio home tests', () => {

  test.beforeEach(async ({ page }) => {
    await page.goto('/');
  });

  test('RStudio icon should be present', async({ page }) => {
    expect(await page.waitForSelector("#rsw-icon")).toBeTruthy();
  });
  
  test('return home command should be present', async ({
    page,
  }) => {
    await page.click('div .lm-MenuBar-itemLabel >> text=View');
    await page.click('text=Activate Command Palette');
    await page.fill(
      '[aria-label="Command Palette Section"] [placeholder="SEARCH"]',
      'RStudio Workbench'
    );
  
    expect(await page.waitForSelector('text=Return to RStudio Workbench Home')).toBeTruthy()
  });
});
