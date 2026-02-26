import { defineConfig, devices } from '@playwright/test'
import dotenv from 'dotenv'
import path from 'path'

dotenv.config({ path: path.resolve(__dirname, '.env') })

export default defineConfig({
  testDir: './tests',
  timeout: 90_000, // Increased timeout for resource-intensive tests
  workers: process.env.CI ? 3 : 2, // CI has more resources (8-core runner)
  retries: process.env.CI ? 2 : 0,
  reporter: [
    ['html', { outputFolder: 'playwright-report', open: 'never' }],
    ['json', { outputFile: 'playwright-report/test-results.json' }],
    ['list']
  ],
  outputDir: 'test-results',
  fullyParallel: true, // Tests within file still run in parallel
  grep: process.env.TEST_TAG ? new RegExp(`@${process.env.TEST_TAG}`) : undefined,
  use: {
    baseURL: process.env.WORKBENCH_URL || 'http://localhost:8787',
    headless: true,
    trace: process.env.CI ? 'on' : 'retain-on-failure', // Always capture traces in CI for full HTML report
    screenshot: 'only-on-failure',
    video: 'retain-on-failure',
    actionTimeout: 15_000, // Increase individual action timeout
    navigationTimeout: 30_000, // Increase navigation timeout
    ignoreHTTPSErrors: true // Accept self-signed certificates for local OAuth mocks
  },
  projects: [{ name: 'chromium', use: { ...devices['Desktop Chrome'] } }]
})
