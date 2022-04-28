/*
 * rstudio-home.spec.ts
 *
 * Copyright (C) 2021 by RStudio, PBC
 *
 */

import { test, expect } from '@playwright/test';

const TARGET_URL = process.env.TARGET_URL ?? 'http://localhost:8888';

// selectors
const rstudio_sidebar_icon_selector = 'li[data-id="RStudio-Workbench-tab"]';
const rstudio_widget_selector = '.jp-RStudioWorkbenchWidget';

test('RStudio Proxied Servers view should be present', async({ page }) => {
  await page.goto(`${TARGET_URL}/lab`);
  await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
  await page.waitForSelector('div[role="main"] >> text=Launcher');

  expect(await page.waitForSelector(rstudio_sidebar_icon_selector)).toBeTruthy();
  await page.click(rstudio_sidebar_icon_selector)

  expect(await page.waitForSelector(rstudio_widget_selector)).toBeTruthy();
  expect(await page.waitForSelector('header >> text="Proxied Servers"')).toBeTruthy();
});

