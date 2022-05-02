import { Page } from '@playwright/test';

export async function sendTextToTerminal(page: Page, text: string) {
    // !!! maybe should be click or fill?
    await page.waitForSelector('textarea[aria-label="Terminal input"]');
    await page.keyboard.type(text);
    await page.keyboard.press('Enter');
}
