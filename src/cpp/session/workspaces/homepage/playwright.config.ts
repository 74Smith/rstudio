import { defineConfig } from "@playwright/test"
export default defineConfig({
  timeout: 30_000,
  retries: 1,
  use: {
    headless: true,
    viewport: { width: 1280, height: 720 },
    actionTimeout: 0,
    ignoreHTTPSErrors: true,
    video: "retain-on-failure",
    screenshot: "only-on-failure"
  },
  projects: [
    {
      name: "component-tests",
      testMatch: "/src/**/*.pwtest.ts*",
      use: {
        baseURL: "http://localhost:3043"
      }
    },
    {
      name: "component-tests:debug",
      testMatch: "/src/**/*.pwtest.ts",
      use: {
        baseURL: "http://localhost:3043",
        headless: false,
        launchOptions: {
          slowMo: 500 // Slowing down for debugging purposes
        }
      }
    }
  ]
})
