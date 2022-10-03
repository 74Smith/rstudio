/*
 * proxy-quarto-server.spec.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 */

import { test, expect } from '@playwright/test';

import * as cp from '../helpers/command-palette';
import * as term from '../helpers/terminal';
import { s_launcherTab, s_rsSidebarIcon, s_quartoServer } from '../helpers/selectors';
import { kQuartoApp } from '../../src/constants';

test.describe('RStudio side bar widget tests', () => {

  test.beforeEach(async ({ page }) => {
    await page.goto('/');
    await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
    await page.waitForSelector('#jp-MainLogo');

    // If a test fails, it won't clean up after itself so we cautiously close all tabs
    // before running a test
    await cp.closeAllTabs(page);
    await page.waitForSelector(s_launcherTab);

    await page.click(s_rsSidebarIcon); // open proxied servers view
  });

  test.afterEach(async ({ page }) => {
    await term.sendInterruptToTerminal(page);
    await page.click(s_rsSidebarIcon); // close proxied servers view
    await cp.closeAllTabs(page);
  });

  test('Servers should appear in Proxied Servers view (Quarto / Notebook)', async({ page }) => {
    await cp.openNewTerminal(page);
    await term.sendTextToTerminal(page, 'cd ./resources; quarto preview ./basics-jupyter.ipynb');
    expect((await page.locator(s_quartoServer).textContent()).includes(`resources - ${kQuartoApp}`)).toBe(true)
  });
});

