import { defineConfig } from "@playwright/test"
export default defineConfig({
  timeout: 30_000,
  retries: 0,
  use: {
    headless: true,
    viewport: { width: 1280, height: 720 },
    actionTimeout: 0,
    ignoreHTTPSErrors: true
  },
  projects: [
    {
      name: "component-tests",
      testMatch: "/src/**/*.pwtest.ts",
      use: {
        baseURL: "http://localhost:3043"
      }
    }
  ]
})
