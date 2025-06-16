import { test, expect } from "@playwright/test"

test("Toast should dismiss itself after pressing Escape", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/toasts--default")
  const button = page.getByRole("button", { name: "Show Toast" })
  await button.click()

  const title = page.getByText("Starting Session")
  const description_1 = page.getByText('Session will open when ready.')
  const description_2 = page.getByText('Press `ESCAPE` or click "Cancel" to remain on this page.')
  await title.waitFor()
  await description_2.waitFor()

  expect(title).toBeVisible()
  expect(description_1).toBeVisible()
  expect(description_2).toBeVisible()

  await page.keyboard.press("Escape")
  await title.waitFor({ state: "hidden" })

  expect(title).toBeHidden()
  expect(description_1).toBeHidden()
  expect(description_2).toBeHidden()
})
