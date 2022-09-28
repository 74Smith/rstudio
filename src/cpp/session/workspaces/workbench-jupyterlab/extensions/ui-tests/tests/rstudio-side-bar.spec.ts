/*
 * rstudio-side-bar.spec.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 */

import { test, expect } from '@playwright/test';

import * as cp from '../helpers/command-palette';
import { s_launcherTab, s_rsProxiedServersHeader, s_rsSidebarIcon, s_rsWidget } from '../helpers/selectors';

test.describe('RStudio side bar widget tests', () => {

  test.beforeEach(async ({ page }) => {
    await page.goto('/');
    await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
    await page.waitForSelector('#jp-MainLogo');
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

