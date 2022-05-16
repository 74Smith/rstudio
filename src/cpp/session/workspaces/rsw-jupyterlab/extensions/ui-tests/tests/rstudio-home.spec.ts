/*
 * rstudio-home.spec.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

import { test, expect } from '@playwright/test';

import * as cp from '../helpers/command-palette';
import { s_launcherTab, s_rsHomeIcon } from '../helpers/selectors';
import { passCommandToCommandPalette } from '../helpers/command-palette';

test.describe('RStudio home tests', () => {

  test.beforeEach(async ({ page }) => {
    await page.goto('/');
    await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
    await page.waitForSelector('#jp-MainLogo');
  });

  test('RStudio home icon should be present', async({ page }) => {
    expect(await page.waitForSelector(s_rsHomeIcon)).toBeTruthy();
  });
  
  test('RStudio return home command should be present', async ({
    page,
  }) => {
    await page.waitForSelector(s_rsHomeIcon);
    await passCommandToCommandPalette(page, 'RStudio Workbench');
    expect(await page.waitForSelector('text=Return to RStudio Workbench Home')).toBeTruthy()
  });

});
