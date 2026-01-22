import { LoginPage } from '../pages/login.page';
import { Page, expect } from '@playwright/test';

export async function performLogin(page: Page, username: string, password: string, staySignedIn: boolean = false): Promise<void> {
    const loginPage = new LoginPage(page);
    await page.goto('/'); // root should redirect to login
    // we're talking to the right host/port
    await expect(page).toHaveURL(/127\.0\.0\.1:8787|localhost:8787/)

    await expect(loginPage.username).toBeVisible({ timeout: 15000 });
    await loginPage.username.fill(username);
    await loginPage.password.fill(password);
    await loginPage.staySignedInCheckbox.check();
    //  check the checkbox is staySignedIn is true, then go ahead and put staySinedIn checkbox and check if it is cheked, but if staySignedIn is false, then login 
    if (staySignedIn) {
        await loginPage.staySignedInCheckbox.check();
        const isChecked = await loginPage.staySignedInCheckbox.isChecked();
        expect(isChecked).toBe(true);
    }
    else {
        await loginPage.staySignedInCheckbox.uncheck();
        const isChecked = await loginPage.staySignedInCheckbox.isChecked();
        expect(isChecked).toBe(false);
    }
    await loginPage.signinButton.click();
    await expect(page.locator('#posit-title')).toBeVisible({ timeout: 15000 });
    await expect(page.locator('#current-user')).toBeVisible({ timeout: 15000 });
}
