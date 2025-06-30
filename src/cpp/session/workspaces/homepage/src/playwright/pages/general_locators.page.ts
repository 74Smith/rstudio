import type { Page, Locator } from "@playwright/test"
export class GeneralLocatorsPage {
  readonly page: Page

  constructor(page: Page) {
    this.page = page
  }
  h1_exact_text(text: string): Locator {
    return this.page.getByRole("heading", { level: 1, name: text, exact: true })
  }
  h2_exact_text(text: string): Locator {
    return this.page.getByRole("heading", { level: 2, name: text, exact: true })
  }
  h3_exact_text(text: string): Locator {
    return this.page.getByRole("heading", { level: 3, name: text, exact: true })
  }
  h4_exact_text(text: string): Locator {
    return this.page.getByRole("heading", { level: 4, name: text, exact: true })
  }
  exact_text(text: string): Locator {
    return this.page.getByText(text, { exact: true })
  }
  contains_text(text: string): Locator {
    return this.page.getByText(text)
  }
  button_by_name(name: string): Locator {
    return this.page.getByRole("button", { name: name })
  }
  checkbox_by_name(name: string): Locator {
    return this.page.getByRole("checkbox", { name: name })
  }
  combobox_by_name(name: string): Locator {
    return this.page.getByRole("combobox", { name: name })
  }
  option_by_name(name: string): Locator {
    return this.page.getByRole("option", { name: name })
  }
  tab_by_name(name: string): Locator {
    return this.page.getByRole("tab", { name: name })
  }
  dialog_by_text(text: string): Locator {
    return this.page.getByRole("dialog").getByText(text)
  }
  cell_by_name(name: string): Locator {
    return this.page.getByRole("cell", { name })
  }

  // Helpers
  async wait_for_storybook_component_to_load() {
    await this.page.waitForSelector("#storybook-root")
  }
}
