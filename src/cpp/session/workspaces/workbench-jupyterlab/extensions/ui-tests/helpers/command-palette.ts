/*
 * command-palette.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 */

import { Page } from "@playwright/test";

async function openCommandPalette(page: Page) {
  await page.waitForSelector('div .lm-MenuBar-itemLabel >> text=View');
  await page.click('div .lm-MenuBar-itemLabel >> text=View');
  await page.click('text=Activate Command Palette');
}

export async function passCommandToCommandPalette(page: Page, command: string) {
  await openCommandPalette(page);
  await page.fill(
    '[aria-label="Command Palette Section"] [placeholder="SEARCH"]',
    command
  );
} 

export async function closeAllTabs(page: Page) {
  await passCommandToCommandPalette(page, 'Close All Tabs');
  await page.waitForSelector('mark >> text=Close');
  await page.waitForSelector('mark >> text=All');
  await page.waitForSelector('mark >> text=Tabs');
  await page.keyboard.press('Enter');
}

export async function openNewTerminal(page: Page) {
  await passCommandToCommandPalette(page, 'New Terminal');
  await page.waitForSelector('mark >> text=New');
  await page.waitForSelector('mark >> text=Terminal');
  await page.keyboard.press('Enter');
}
