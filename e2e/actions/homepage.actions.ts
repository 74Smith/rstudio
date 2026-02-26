import { Page, expect, Locator } from '@playwright/test';
import {Homepage} from '../pages/homepage.page';
import { RStudioSessionPage } from '../pages/rstudio_session.page';
import { IDEActions } from './ide_base.actions';
import { LoginPage } from '../pages/login.page';

export class HomepageActions {
    readonly page: Page;
    readonly homepage: Homepage;
    readonly rstudioSessionPage: RStudioSessionPage;
    readonly ideActions: IDEActions;
    readonly loginPage: LoginPage;

    constructor(page: Page) {
        this.page = page;
        this.homepage =  new Homepage(page);
        this.rstudioSessionPage = new RStudioSessionPage(page);
        this.ideActions = new IDEActions(page);
        this.loginPage = new LoginPage(page);
    }

    async clickOnSessionCheckbox(sessionName: string): Promise<void> {
        const checkbox = this.page.locator(`[aria-label='select ${sessionName}']`);
        await expect(checkbox).toBeVisible();
        await checkbox.click();
    }

    async quitSessionByName(sessionName: string): Promise<void> {
        await this.clickOnSessionCheckbox(sessionName);
        await expect(this.homepage.quitButton).toBeVisible();
        await this.homepage.quitButton.click();
        await expect(this.homepage.sessionByNameText(sessionName)).not.toBeVisible({ timeout: 30_000 });
    }

    async clickOnActiveSessionLinkFromHomepageBySessionName(sessionName: string): Promise<void> {
        const sessionLink = this.page.getByRole("link", { name: sessionName });
        await expect(sessionLink).toBeVisible();
        await sessionLink.click();
    }

    async loadHomepage(baseUrl: string): Promise<void> {
        try {
            await expect(this.page).toHaveTitle("Posit Workbench", { timeout: 10_000 });
        } catch (error) {
            console.warn(`Warning: ${error}. The page title is not 'Posit Workbench'.`);
        }
        await expect(this.homepage.positWorkbenchLogo).toBeVisible({ timeout: 10_000 });
        await expect(this.homepage.newSessionButton).toBeVisible({ timeout: 10_000 });
        await this.page.waitForTimeout(100);
    }

    selectorFromLocator(locator: Locator): string {
        const reprString = locator.toString();
        const pattern = /selector='([^']*)'/;
        const match = reprString.match(pattern);

        if (match) {
            return match[1];
        } else {
            throw new Error("Selector value not found");
        }
    }

    async startNewSession(options: {
        sessionType: 'RStudio' | 'JupyterLab' | 'VS Code' | 'Positron';
        autoJoin?: boolean;
        sessionName?: string;
        memory?: string;
        cpu?: string;
        cluster?: string;
        image?: string;
    }): Promise<void> {
        const { sessionType, autoJoin = true, sessionName, memory, cpu, cluster, image } = options;

        await this.waitForPageToLoad();
        await expect(this.homepage.newSessionBtn).toBeVisible({ timeout: 10_000 });
        await this.homepage.newSessionBtn.click();
        await this.homepage.getIDEForNewSessionElement(sessionType).click();

        await expect(this.homepage.sessionNameField).toBeVisible();

        if (memory !== undefined) {
            await expect(this.homepage.memoryInput).toBeVisible({ timeout: 15_000 });
            await this.homepage.memoryInput.fill(memory);

            if ((await this.homepage.memoryInput.inputValue()) !== memory) {
                await this.homepage.memoryInput.clear();
                await this.homepage.memoryInput.fill(memory);
            }
            await expect(this.homepage.memoryInput).toHaveValue(memory);
        }

        if (cpu !== undefined) {
            await this.homepage.cpusInput.clear();
            await this.homepage.cpusInput.fill(cpu);
        }

        await expect(this.homepage.launchButton).toBeEnabled({ timeout: 8_000 });

        if (sessionName !== undefined) {
            await this.homepage.sessionNameField.clear();
            await this.homepage.sessionNameField.fill(sessionName);
        }

        if (autoJoin) {
            if (!(await this.homepage.autoJoinCheckbox.isChecked())) {
                await this.homepage.autoJoinCheckbox.click();
            }
        } else {
            if (await this.homepage.autoJoinCheckbox.isChecked()) {
                await this.homepage.autoJoinCheckbox.click();
            }
        }

        await this.homepage.launchButton.click({ timeout: 5_000 });

        if (!autoJoin) {
            return;
        }

        if (sessionType === 'RStudio') {
            if (!(await this.ideActions.isRstudioVisible(30))) {
                await this.tryAndClickSessionToStart(sessionType, 'Active');
            }
        } else {
            await this.tryAndClickSessionToStart(sessionType, 'Active');
        }
    }

    async tryAndClickSessionToStart(sessionType: string, sessionState: string): Promise<void> {
        try {
            await expect(this.homepage.topSession).toContainText(sessionType, { timeout: 10_000 });
            await this.page.waitForTimeout(2000);
            await this.homepage.topSessionLink.click();
        } catch (error) {
            // Session might auto-load
        }
    }

    async waitForPageToLoad(): Promise<void> {
        await expect(this.homepage.newSessionBtn).toBeVisible({ timeout: 60_000 });
        await this.page.waitForTimeout(100);
    }

    async waitForSessionStatus(sessionName: string, status: string, timeout: number = 90): Promise<void> {
        await expect(this.homepage.sessionStatusBySessionName(sessionName)).toHaveText(status, { timeout: timeout * 1000 });
    }

    async signOut(): Promise<void> {
        await this.homepage.currentUser.click();
        await expect(this.homepage.signOutBtn).toBeVisible({ timeout: 10_000 });
        await this.homepage.signOutBtn.click();
        await expect(this.loginPage.username).toBeVisible({ timeout: 10_000 });
    }

    async navigateToHomepageSettings(): Promise<void> {
        await this.homepage.currentUser.click();
        await expect(this.homepage.homepageSettingsBtn).toBeVisible({ timeout: 10_000 });
        await this.homepage.homepageSettingsBtn.click();
        await expect(this.homepage.settingsHeader).toBeVisible({ timeout: 10_000 });
    }

    async quitAllSessions(): Promise<void> {
        await expect(this.homepage.quitAllBtn).toBeVisible({ timeout: 10_000 });
        await this.homepage.quitAllBtn.click();
        await expect(this.homepage.confirmQuit).toBeVisible({ timeout: 10_000 });
        await this.homepage.confirmQuit.click();
    }

    async tryQuitAllSessions(): Promise<void> {
        try {
            await this.quitAllSessions();
        } catch {
            // No sessions to quit
        }
    }

    async isRStudioHomepageVisible(timeout: number = 10000): Promise<boolean> {
        try {
            await expect(this.homepage.homepageHeader).toBeVisible({ timeout });
            return true;
        } catch {
            return false;
        }
    }

    async clickCheckboxBySessionName(sessionName: string): Promise<void> {
        await this.clickOnSessionCheckbox(sessionName);
    }

    async clickQuitButton(): Promise<void> {
        await expect(this.homepage.quitButton).toBeVisible();
        await this.homepage.quitButton.click();
    }

    async expectSessionVisible(sessionName: string, timeout: number = 30000): Promise<void> {
        await expect(this.homepage.sessionByNameLink(sessionName)).toBeVisible({ timeout });
    }

    async expectSessionNotVisible(sessionName: string, timeout: number = 30000): Promise<void> {
        await expect(this.homepage.sessionByNameLink(sessionName)).not.toBeVisible({ timeout });
    }

    async expectNoProjects(timeout: number = 30000): Promise<void> {
        await expect(this.homepage.noProjects).toBeVisible({ timeout });
    }

    async expectHomepageVisible(timeout: number = 30000): Promise<void> {
        await expect(this.homepage.homepageHeader).toBeVisible({ timeout });
    }
}
