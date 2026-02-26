import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';
import { IDE } from './ide_base.page';
import { Modal } from './ide_modals.page';
import { ConsolePane } from './console_pane.page';

export class SourcePane extends PageObject {
  public ide: IDE;
  public modal: Modal;
  public console: ConsolePane;
  public content: Locator;
  public selectedTab: Locator;
  public saveBtn: Locator;
  public visualEditorContent: Locator;
  public runTestsBtn: Locator;
  public runCodeBtn: Locator;
  public contentPane: Locator;

  constructor(page: Page) {
    super(page);
    this.ide = new IDE(page);
    this.modal = new Modal(page);
    this.console = new ConsolePane(page);
    this.content = page.locator("//div[@role='tabpanel' and not(contains(@style, 'display: none'))]//*[starts-with(@id,'rstudio_source_text_editor')]//*[@class='ace_content']");
    this.selectedTab = page.locator("[class*='rstudio_source_panel'] [class*='PanelTab-selected']");
    this.saveBtn = page.locator("[class*='rstudio_source_panel'] [title*='Save current doc']");
    this.visualEditorContent = page.locator("//div[@role='tabpanel' and not(contains(@style, 'display: none'))]//*[starts-with(@class,'body')]");
    this.runTestsBtn = page.locator("[title*='Run tests']");
    this.runCodeBtn = page.locator("[title*='Run the current line or selection']");
    this.contentPane = page.locator("//div[@role='tabpanel' and not(contains(@style, 'display: none'))]//*[starts-with(@id,'rstudio_source_text_editor')]//*[@class='ace_content']");
  }

  async sendText(value: string): Promise<void> {
    await this.content.type(value);
  }

  async saveFile(fileName: string): Promise<void> {
    const { expect } = await import('@playwright/test');
    await this.saveBtn.waitFor({ state: 'visible', timeout: 10000 });
    await this.saveBtn.click();
    await this.modal.saveFile(fileName);
    await expect(this.selectedTab).toContainText(fileName, { timeout: 10000 });
  }
}
