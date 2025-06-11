import { test, expect } from "@playwright/test"

test("Session name: edit", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-session-name-editor--editing")
  await page.getByRole("textbox").fill("Test Session Name")
  // grab a request payload from the network when clicking the button
  const [request] = await Promise.all([
    page.waitForResponse((res) => res.url().includes("/api/set_session_label") && res.request().method() === "POST"),
    page.getByRole("button").first().click()
  ])
  // confirm that the request was made with the correct payload
  const url = new URL(request.url())
  const session_id_url_param = url.searchParams.get("sessionId")
  expect(session_id_url_param).toEqual("1")
  // wait for the textbox to be updated
  await page.waitForTimeout(1000) // wait for the request to complete
  expect(page.getByRole("textbox")).toHaveValue("Test Session Name")
})

test("Session name: edit with Enter key", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-session-name-editor--editing")
  await page.getByRole("textbox").fill("Test Session Name")
  await page.keyboard.press("Enter")
  expect(page.getByRole("textbox")).toHaveValue("Test Session Name")
})

test("Session name: cancel edit", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-session-name--default")
  //   hover over the element
  await page.getByRole("link").hover()
  await page.getByRole("button").click()
  await page.getByRole("textbox").fill("Test Session Name")
  await page.getByRole("button").nth(1).click()
  expect(page.getByText("tom-session-one")).toBeVisible()
  expect(page.getByRole("link", { name: "tom-session-one" })).toBeVisible()
})

test("Session name: cancel edit with Escape key", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-session-name--default")
  //   hover over the element
  await page.getByRole("link").hover()
  await page.getByRole("button").click()
  await page.getByRole("textbox").fill("Test Session Name")
  await page.keyboard.press("Escape")
  expect(page.getByText("tom-session-one")).toBeVisible()
  expect(page.getByRole("link", { name: "tom-session-one" })).toBeVisible()
})

test("Session name: empty name error", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-session-name-editor--editing")
  await page.getByRole("textbox").fill("")
  expect(page.getByText("Session name cannot be empty")).toBeVisible()
})

test("Session name: loading state", async ({ page }) => {
  await page.goto("/iframe.html?path=/story/projects-tab-session-name-editor--loading")
  await page.getByRole("textbox").fill("Test Session Name")
  // grab a request payload from the network when clicking the button
  await page.keyboard.press("Enter")
  // confirm that the request status stays in pending status
  await page.locator("//*[contains(@class, 'loading-state-spin')]").isVisible()
})
