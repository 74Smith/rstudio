/*
 * rstudio-home.spec.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 */

import { test, expect } from '@playwright/test';

import { s_rsHomeIcon } from '../helpers/selectors';
import { passCommandToCommandPalette } from '../helpers/command-palette';

test.describe('Posit Workbench home tests', () => {

  test.beforeEach(async ({ page }) => {
    await page.goto('/');
    await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
    await page.waitForSelector('#jp-MainLogo');
  });

  test('Posit Workbench home icon should be present', async({ page }) => {
    expect(await page.waitForSelector(s_rsHomeIcon)).toBeTruthy();
  });
  
  test('Posit Workbench return home command should be present', async ({
    page,
  }) => {
    await page.waitForSelector(s_rsHomeIcon);
    await passCommandToCommandPalette(page, 'Posit Workbench');
    expect(await page.waitForSelector('text=Return to Posit Workbench Home')).toBeTruthy()
  });

});
