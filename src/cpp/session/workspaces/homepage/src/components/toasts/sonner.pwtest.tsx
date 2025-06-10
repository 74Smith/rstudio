import { test, expect } from "@playwright/test"

test("Toast should dismiss itself after pressing Escape", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/notifications--default")

  const button = page.getByRole("button", { name: "Show Toast" })
  await button.click()

  const title = page.getByText("Starting Session")
  const description = page.getByText('Press `ESCAPE` or click "Cancel" to remain on this page.')
  await title.waitFor()
  await description.waitFor()

  expect(title).toBeVisible()
  expect(description).toBeVisible()

  await page.keyboard.press("Escape")
  await title.waitFor({ state: "hidden" })

  expect(title).toBeHidden()
  expect(description).toBeHidden()
})
