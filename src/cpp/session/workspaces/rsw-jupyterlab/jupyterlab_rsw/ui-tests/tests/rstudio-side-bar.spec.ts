/*
 * rstudio-side-bar.spec.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

import { test, expect } from '@playwright/test';

import * as cp from '../helpers/command-palette';
import { s_launcherTab, s_rsProxiedServersHeader, s_rsSidebarIcon, s_rsWidget } from '../helpers/selectors';

test.describe('RStudio side bar widget tests', () => {

  test.beforeEach(async ({ page }) => {
    await page.goto('/');

    // If a test fails, it won't clean up after itself so we cautiously close all tabs
    // before running a test
    await cp.closeAllTabs(page);
    await page.waitForSelector(s_launcherTab);
    await page.click(s_rsSidebarIcon);
  });

  test.afterEach(async ({ page }) => {
      await page.click(s_rsSidebarIcon);
  });

  test('RStudio Proxied Servers header should be present', async({ page }) => {
    expect(await page.waitForSelector(s_rsWidget)).toBeTruthy();
    expect(await page.waitForSelector(s_rsProxiedServersHeader)).toBeTruthy();
  });

});

