import { Page, Locator, expect } from '@playwright/test';

export class LoginPage {
    readonly username: Locator;
    readonly password: Locator;
    readonly signinButton: Locator;
    readonly staySignedInCheckbox: Locator;

    constructor(page: Page) {
        this.username = page.locator('#username');
        this.password = page.locator('#password');
        this.signinButton = page.locator('#signinbutton');
        this.staySignedInCheckbox = page.locator('#staySignedIn');
    }

}
