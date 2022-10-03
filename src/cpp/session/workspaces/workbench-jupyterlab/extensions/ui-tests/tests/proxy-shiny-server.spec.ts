/*
 * proxy-shiny-server.spec.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 */

import { test, expect } from '@playwright/test';

import * as cp from '../helpers/command-palette';
import * as term from '../helpers/terminal';
import { s_launcherTab, s_rsSidebarIcon, s_shinyServer } from '../helpers/selectors';
import { kShinyApp } from '../../src/constants';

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
    await term.sendInterruptToTerminal(page);
    await cp.closeAllTabs(page);
  });

  test('Servers started before Proxied Servers view opened should appear in list (Shiny)', async({ page }) => {
    await cp.openNewTerminal(page);
    await term.sendTextToTerminal(page, 'cd ./resources; Rscript -e "shiny::runApp()"');
    await page.click(s_rsSidebarIcon); // open view
    expect((await page.locator(s_shinyServer).textContent()).includes(`resources - ${kShinyApp}`)).toBe(true)
    await page.click(s_rsSidebarIcon); // close view
  });

});

