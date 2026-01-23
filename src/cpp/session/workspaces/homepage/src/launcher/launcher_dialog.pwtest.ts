import { test, expect } from "@playwright/test"
import { LauncherDialogPage } from "../playwright/pages/launcher_dialog.page"
import { GeneralLocatorsPage } from "@/playwright/pages/general_locators.page"

interface LaunchPostData {
  launch_parameters: {
    cluster: string
    name: string
  }
  workbench: string
  project_id: string
}

test("Start the session smoke", async ({ page }) => {
  const launcherDialogPage = new LauncherDialogPage(page)
  await page.goto("/iframe.html?path=/story/launcher-launcher-dialog--default")
  await launcherDialogPage.click_ide_tab_by_name("VS Code")
  const [request] = await Promise.all([
    page.waitForRequest((req) => req.url().includes("/api/new_session_url") && req.method() === "POST"),
    page.waitForResponse((res) => res.url().includes("/api/new_session_url")),
    launcherDialogPage.launch_session_button.click()
  ])
  const postData = JSON.parse(request.postData() ?? "{}") as LaunchPostData
  expect(postData.launch_parameters.cluster).toBe("Local")
  expect(postData.launch_parameters.name).toBe("VS Code Session 2")
  expect(postData.workbench).toBe("VS Code")
  expect(postData.project_id).toMatch(/^[a-zA-Z0-9-]+$/) // Ensure project_id is a valid string
  expect(postData.project_id.length).toBeGreaterThan(0) // Ensure project_id is not empty
})

test("Session name is required when creating the session", async ({ page }) => {
  const launcherDialogPage = new LauncherDialogPage(page)
  const gen_locators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/launcher-launcher-dialog--default")
  await gen_locators.wait_for_storybook_component_to_load()
  await launcherDialogPage.session_name_input.fill("")
  await gen_locators.exact_text("A name is required").isVisible()
  await expect(launcherDialogPage.launch_session_button).toBeDisabled()
})

test("Session name is present", async ({ page }) => {
  const launcherDialogPage = new LauncherDialogPage(page)
  await page.goto("/iframe.html?path=/story/launcher-launcher-dialog--default")
  // the model has sessions in it already, so these names require indexes
  const ideTabs = [
    { name: "VS Code", sessionName: "VS Code Session 2" },
    { name: "RStudio Pro", sessionName: "RStudio Pro Session 3" },
    { name: "Positron Pro", sessionName: "Positron Pro Session 2" },
    { name: "JupyterLab", sessionName: "JupyterLab Session" }
  ]
  await launcherDialogPage.join_session_when_ready_button.isVisible()
  await launcherDialogPage.notify_when_session_is_ready_button.isVisible()

  for (const { name, sessionName } of ideTabs) {
    const tabButton = page.getByRole("tab", { name })
    await tabButton.click()
    const sessionNameInput = page.getByRole("textbox", { name: "Session name" })
    await expect(sessionNameInput).toHaveValue(sessionName)
  }
})

test("All cluster options for each ide are present", async ({ page }) => {
  const launcherDialogPage = new LauncherDialogPage(page)
  await page.goto("/iframe.html?path=/story/launcher-launcher-dialog--default")
  const ideTab: string[] = ["VS Code", "RStudio Pro", "Positron Pro", "JupyterLab", "Jupyter Notebook"]
  const expectedClusterOptions: string[] = ["Kubernetes", "Local", "Slurm"]

  for (const tabName of ideTab) {
    await launcherDialogPage.click_ide_tab_by_name(tabName)
    await launcherDialogPage.cluster.click()
    for (const option of expectedClusterOptions) {
      await expect(launcherDialogPage.cluster_option(option)).toBeVisible()
    }
    //   close the dropdown
    await page.keyboard.press("Escape")
    await page.waitForTimeout(100)
  }
})

test.skip("Positron Pro and JupyterLab all fields for all clusters are dispalyed correctly", async ({ page }) => {
  const launcherDialogPage = new LauncherDialogPage(page)
  const ideTab: string[] = ["Positron Pro", "JupyterLab"]
  const resourceProfileOptions: string[] = ["Default", "Small", "Default Gpu", "Huge Memory", "Custom"]
  await page.goto("/iframe.html?path=/story/launcher-launcher-dialog--default")
  for (const tabName of ideTab) {
    await launcherDialogPage.click_ide_tab_by_name(tabName)
    await launcherDialogPage.cluster.click()
    await launcherDialogPage.cluster_option("Kubernetes").click()
    await page.getByText("Cluster Options").isVisible()
    await page.getByText("When selecting a memory amount, use at least 4 GB").isVisible()
    await page.getByText("Resource Profile").isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).click()

    for (const option of resourceProfileOptions) {
      await expect(launcherDialogPage.resource_profile_option(option)).toBeVisible()
    }

    //   close the dropdown
    await page.keyboard.press("Escape")
    await page.waitForTimeout(100)

    await page.getByText("CPUs").isVisible()
    await expect(page.locator("#rstudio_label_cpus")).toHaveValue("1")
    await page.getByText("Memory (GB)").isVisible()
    await expect(page.locator("#rstudio_label_memory")).toHaveValue("4")
    await expect(page.locator("#rstudio_group_image").locator("label")).toHaveText("Image")
    await expect(page.locator("#rstudio_label_image").locator("span")).toHaveText("latest (default)")
    await page.getByRole("button", { name: "Edit" }).click()
    await page.locator("#rstudio_label_image").fill("my-latest")
    await page.getByRole("button", { name: "Presets" }).click()
    await expect(page.locator("#rstudio_label_image").locator("span")).toHaveText("my-latest")
    await page.locator("#rstudio_label_image").click()
    await page.getByRole("option", { name: "my-latest" }).isVisible()
    await page.getByRole("option", { name: "latest (default)" }).isVisible()
    await page.getByRole("option", { name: "latest (default)" }).click()

    await launcherDialogPage.cluster.click()
    await launcherDialogPage.cluster_option("Slurm").click()
    await page.getByText("Cluster Options").isVisible()
    await page.getByText("When selecting a memory amount, use at least 4 GB").isVisible()
    await page.getByText("Resource Profile").isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).click()
    for (const option of resourceProfileOptions) {
      const resourceProfileOption = page.getByRole("option", { name: option, exact: true })
      await expect(resourceProfileOption).toBeVisible()
    }

    //   close the dropdown
    await page.keyboard.press("Escape")
    await page.waitForTimeout(100)

    await page.getByText("CPUs").isVisible()
    await expect(page.locator("#rstudio_label_cpus")).toHaveValue("1")
    await page.getByText("Memory (GB)").isVisible()
    await expect(page.locator("#rstudio_label_memory")).toHaveValue("1")
    await expect(page.locator("#rstudio_group_queue").locator("label")).toHaveText("Queue")
    await expect(page.locator("#rstudio_label_queue").locator("span")).toHaveText("main")
    await page.locator("#rstudio_label_queue").click()
    await page.getByRole("option", { name: "main" }).isVisible()
    await page.getByRole("option", { name: "backup" }).isVisible()
    await page.getByRole("option", { name: "backup" }).click()
    await expect(page.locator("#rstudio_label_queue").locator("span")).toHaveText("backup")
    await launcherDialogPage.cluster.click()
    await launcherDialogPage.cluster_option("Local").click()
  }
})

test.skip("VS Code and RStudio Pro all fields for all clusters are dispalyed correctly", async ({ page }) => {
  const launcherDialogPage = new LauncherDialogPage(page)
  const ideTab: string[] = ["VS Code", "RStudio Pro"]
  const resourceProfileOptions: string[] = ["Default", "Small", "Default Gpu", "Huge Memory", "Custom"]
  await page.goto("/iframe.html?path=/story/launcher-launcher-dialog--default")
  for (const tabName of ideTab) {
    await launcherDialogPage.click_ide_tab_by_name(tabName)
    await launcherDialogPage.cluster.click()
    await launcherDialogPage.cluster_option("Kubernetes").click()
    await page.getByText("Cluster Options").isVisible()
    await page.getByText("When selecting a memory amount, use at least 4 GB").isVisible()
    await page.getByText("Resource Profile").isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).click()

    for (const option of resourceProfileOptions) {
      await expect(launcherDialogPage.resource_profile_option(option)).toBeVisible()
    }

    //   close the dropdown
    await page.keyboard.press("Escape")
    await page.waitForTimeout(100)

    await page.getByText("CPUs").isVisible()
    await expect(page.locator("#rstudio_label_cpus")).toHaveValue("1")
    await page.getByText("Memory (GB)").isVisible()
    await expect(page.locator("#rstudio_label_memory")).toHaveValue("4")
    await expect(page.locator("#rstudio_group_image").locator("label")).toHaveText("Image")
    if (tabName == "VS Code") {
      await expect(page.locator("#rstudio_label_image").locator("span")).toHaveText("vscode-image (default)")
    } else if (tabName == "RStudio Pro") {
      await expect(page.locator("#rstudio_label_image").locator("span")).toHaveText(
        "r-session-complete-preview:dev-jammy-daily (default)"
      )
    }
    await page.getByRole("button", { name: "Edit" }).click()
    await page.locator("#rstudio_label_image").fill("my-latest")
    await page.getByRole("button", { name: "Presets" }).click()
    await expect(page.locator("#rstudio_label_image").locator("span")).toHaveText("my-latest")
    await page.locator("#rstudio_label_image").click()
    await page.getByRole("option", { name: "my-latest" }).isVisible()
    // TODO: Need to fix to have default and edited name
    // await page.getByRole('option', { name: 'vscode-image (default)' }).isVisible();
    await page.getByRole("option", { name: "latest", exact: true }).isVisible()
    await page.getByRole("option", { name: "latest", exact: true }).click()
    await launcherDialogPage.cluster.click()
    await launcherDialogPage.cluster_option("Slurm").click()
    await page.getByText("Cluster Options").isVisible()
    await page.getByText("When selecting a memory amount, use at least 4 GB").isVisible()
    await page.getByText("Resource Profile").isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).isVisible()
    await page.getByRole("combobox", { name: "Resource Profile" }).click()
    for (const option of resourceProfileOptions) {
      await expect(launcherDialogPage.resource_profile_option(option)).toBeVisible()
    }

    //   close the dropdown
    await page.keyboard.press("Escape")
    await page.waitForTimeout(100)

    await page.getByText("CPUs").isVisible()
    await expect(page.locator("#rstudio_label_cpus")).toHaveValue("1")
    await page.getByText("Memory (GB)").isVisible()
    await expect(page.locator("#rstudio_label_memory")).toHaveValue("1")
    await expect(page.locator("#rstudio_group_queue").locator("label")).toHaveText("Queue")
    await expect(page.locator("#rstudio_label_queue").locator("span")).toHaveText("main")
    await page.locator("#rstudio_label_queue").click()
    await page.getByRole("option", { name: "main" }).isVisible()
    await page.getByRole("option", { name: "backup" }).isVisible()
    await page.getByRole("option", { name: "backup" }).click()
    await expect(page.locator("#rstudio_label_queue").locator("span")).toHaveText("backup")
    await launcherDialogPage.cluster.click()
    await launcherDialogPage.cluster_option("Local").click()
  }
})

test("Suspend Session: session name is disabled", async ({ page }) => {
  const launcherDialogPage = new LauncherDialogPage(page)
  await page.goto("/iframe.html?path=/story/launcher-launcher-dialog--existing-session-with-profile")
  // hover over session name input
  await launcherDialogPage.session_name_input.hover({ force: true })
  //  check is the pop up message is visible that explains why the session name is disabled
  await expect(launcherDialogPage.pop_up_message).toBeVisible()
  await expect(launcherDialogPage.pop_up_message).toContainText("Session cannot be renamed while resuming.")
})
