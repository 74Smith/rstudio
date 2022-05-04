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

    // If a test fails, it won't clean up after itself so we cautiously close all tabs
    // before running a test
    await cp.closeAllTabs(page);

    await page.waitForSelector(s_launcherTab);
  });

  test('RStudio home icon should be present', async({ page }) => {
    expect(await page.waitForSelector(s_rsHomeIcon)).toBeTruthy();
  });
  
  test('RStudio return home command should be present', async ({
    page,
  }) => {
    await passCommandToCommandPalette(page, 'RStudio Workbench');
    expect(await page.waitForSelector('text=Return to RStudio Workbench Home')).toBeTruthy()
  });

});
