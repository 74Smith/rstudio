/*
 * rstudio-proxied-servers.spec.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

import { test, expect } from '@playwright/test';

import * as cp from '../helpers/command-palette';
import * as term from '../helpers/terminal';
import { s_launcherTab, s_rsSidebarIcon, s_shinyServer, s_quartoServer } from '../helpers/selectors';

test.describe('RStudio side bar widget tests', () => {

  test.beforeEach(async ({ page }) => {
    await page.goto('/');
    await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
    await page.waitForSelector('#jp-MainLogo');

    // If a test fails, it won't clean up after itself so we cautiously close all tabs
    // before running a test
    await cp.closeAllTabs(page);
    await page.waitForSelector(s_launcherTab);
  });

  test.afterEach(async ({ page }) => {
    await cp.closeAllTabs(page);
  });

  test('Servers should appear in Proxied Servers view (Quarto)', async({ page }) => {
    await page.click(s_rsSidebarIcon);
    await cp.openNewTerminal(page);
    await term.sendTextToTerminal(page, 'cd ./resources; quarto preview ./basics-jupyter.ipynb');
    expect(await page.waitForSelector(s_quartoServer)).toBeTruthy();
  });

  test('Servers started before Proxied Servers view opened should appear in list (Shiny)', async({ page }) => {
    await cp.openNewTerminal(page);
    await term.sendTextToTerminal(page, 'cd ./resources; Rscript -e "shiny::runApp()"');
    await page.click(s_rsSidebarIcon);
    expect(await page.waitForSelector(s_shinyServer)).toBeTruthy();
  });

});

