import { Page, Locator } from '@playwright/test';
import { PageObject } from './page_object_base_classes';
import { IDE } from './ide_base.page';
import { Modal } from './ide_modals.page';

export class ConsolePane extends PageObject {
  public modal: Modal;
  public ide: IDE;
  public consoleTab: Locator;
  public consoleInput: Locator;
  public consoleOutput: Locator;
  public consoleShell: Locator;
  public consoleOutputLast: Locator;
  public consoleOutputLastLine: Locator;
  public desktopClearConsoleBtn: Locator;
  public clearConsoleBtn: Locator;
  public pythonIcon: Locator;
  public interruptRBtn: Locator;
  public tracebackBtn: Locator;
  public stackTrace: Locator;
  public sessionSuspendIcon: Locator;
  public rVersionConsoleNotTabbed: Locator;
  public rVersionConsoleTabbed: Locator;
  public sessionCannotSuspendIcon: Locator;
  public consoleMinimizeBtn: Locator;
  public consoleMaximizeBtn: Locator;
  public consoleRestoreBtn: Locator;

  constructor(page: Page) {
    super(page);
    this.modal = new Modal(this.page);
    this.ide = new IDE(page);

    this.consoleTab = page.locator('#rstudio_workbench_tab_console');
    this.consoleInput = page.locator('#rstudio_console_input');
    this.consoleOutput = page.locator('#rstudio_workbench_panel_console');
    this.consoleShell = page.locator('#rstudio_shell_widget');
    this.consoleOutputLast = page.locator("(//*[@id='rstudio_console_output']/span)[last()]");
    this.consoleOutputLastLine = page.locator("(//*[@id='rstudio_console_output']/span)[last()]/span[last()]");
    this.desktopClearConsoleBtn = page.locator('#rstudio_tb_consoleclear_0');
    this.clearConsoleBtn = page.locator("[id^='rstudio_tb_consoleclear']");
    this.pythonIcon = page.locator('#g1894');
    this.interruptRBtn = page.locator("[id^='rstudio_tb_interruptr']");
    this.tracebackBtn = page.locator("[class*='show_traceback_text']");
    this.stackTrace = page.locator("[class*='stack_trace']");
    this.sessionSuspendIcon = page.locator('#r_session_suspended_console');
    this.rVersionConsoleNotTabbed = page.locator('#rstudio_console_interpreter_version');
    this.rVersionConsoleTabbed = page.locator('#rstudio_console_interpreter_version_tabbed');
    this.sessionCannotSuspendIcon = page.locator('[title*="suspend"]');
    this.consoleMinimizeBtn = page.locator("[aria-label='Minimize Console']");
    this.consoleMaximizeBtn = page.locator("[aria-label='Maximize Console']");
    this.consoleRestoreBtn = page.locator("[aria-label='Restore Console']");
  }

  rVersion(): Locator {
    return this.rVersionConsoleTabbed.or(this.rVersionConsoleNotTabbed).first();
  }

}
