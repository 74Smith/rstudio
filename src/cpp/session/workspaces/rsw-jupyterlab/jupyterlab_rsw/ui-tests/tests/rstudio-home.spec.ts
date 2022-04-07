/*
 * rstudio-home.spec.ts
 *
 * Copyright (C) 2021 by RStudio, PBC
 *
 */

import { test, expect } from '@playwright/test';

const TARGET_URL = process.env.TARGET_URL ?? 'http://localhost:8888';

test('RStudio icon should be present', async({ page }) => {
  await page.goto(`${TARGET_URL}/lab`);
  await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
  //await page.click('button:has-text("No Kernel")')
  await page.waitForSelector('div[role="main"] >> text=Launcher');

  const iconId = "#rsw-icon"
  expect(await page.waitForSelector(iconId)).toBeTruthy();

});

test('return home command should be present', async ({
  page,
}) => {
  await page.goto(`${TARGET_URL}/lab`);
  await page.waitForSelector('#jupyterlab-splash', { state: 'detached' });
  //await page.click('button:has-text("No Kernel")')
  await page.waitForSelector('div[role="main"] >> text=Launcher');

  await page.click('text=View');
  await page.click('text=Activate Command Palette');
  await page.fill(
    '[aria-label="Command Palette Section"] [placeholder="SEARCH"]',
    'RStudio Workbench'
  );

  expect(await page.waitForSelector('text=Return to RStudio Workbench Home')).toBeTruthy()
});
