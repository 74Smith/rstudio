import { test, expect } from "@playwright/test"
import { GeneralLocatorsPage } from "@/playwright/pages/general_locators.page"

test("Footer displays correct info", async ({ page }) => {
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/layout-footer--default")
  gen_locators.wait_for_storybook_component_to_load()
  const footer_info_text = gen_locators.contains_text("Posit Workbench")
  await expect(footer_info_text).toContainText("Posit Workbench")
  const current_year = new Date().getFullYear().toString()
  const posit_link_footer = page.getByRole("link", { name: "© 2009 – " + current_year + " Posit Software" })
  await expect(posit_link_footer).toHaveAttribute("href")
  const licensees_link_footer = page.getByRole("link", { name: "Licenses" })
  await expect(licensees_link_footer).toHaveAttribute("href")
})
