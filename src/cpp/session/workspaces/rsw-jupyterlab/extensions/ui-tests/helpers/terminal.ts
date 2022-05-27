/*
 * terminal.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

import { Page } from '@playwright/test';

export async function sendTextToTerminal(page: Page, text: string) {
    await page.waitForSelector('textarea[aria-label="Terminal input"]');
    await page.keyboard.type(text);
    await page.keyboard.press('Enter');
}
