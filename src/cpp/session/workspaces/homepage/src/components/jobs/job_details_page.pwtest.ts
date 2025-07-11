import { test, expect } from "@playwright/test"
import { JobsTabPage } from "@/playwright/pages/jobs_tab.page"
import { GeneralLocatorsPage } from "@/playwright/pages/general_locators.page"

test("Audited Job Details page has all values present", async ({ page }) => {
  const jobsTabPage = new JobsTabPage(page)
  const genLocators = new GeneralLocatorsPage(page)
  await page.goto("/iframe.html?path=/story/job-details-details-page--audited-job-static")
  await expect(jobsTabPage.audited_job_icon).toBeVisible()
  await expect(genLocators.h2_exact_text("sleep.R")).toBeVisible()
  await expect(jobsTabPage.audited_job_info_card).toBeVisible()
  await expect(jobsTabPage.audit_details_card).toBeVisible()
  await expect(jobsTabPage.job_output_card).toBeVisible()
  await expect(jobsTabPage.jobs_info_card_status_label).toBeVisible()
  await jobsTabPage.check_all_fields_are_present_on_jobs_info_card()
  await jobsTabPage.check_all_fields_are_present_on_audit_details_card()
  await jobsTabPage.check_all_fields_are_present_on_job_output_card()
})

test("Audited Job Details page from running to finished", async ({ page }) => {
  const jobsTabPage = new JobsTabPage(page)
  await page.goto("/iframe.html?path=/story/job-details-details-page--audited-running-to-finished")
  await jobsTabPage.jobs_info_status_check("Pending")
  await expect(jobsTabPage.jobs_info_card_status_label).toHaveText("Pending")
  await jobsTabPage.jobs_info_status_check("Running", { timeout: 15000 })
  await expect(jobsTabPage.jobs_info_card_status_label).toHaveText("Running")
  await jobsTabPage.check_all_fields_are_present_on_resource_usage_and_job_output_card()
  await jobsTabPage.jobs_info_status_check("Finished", { timeout: 150000 })
  await expect(jobsTabPage.jobs_info_card_status_label).toHaveText("Finished")
})
