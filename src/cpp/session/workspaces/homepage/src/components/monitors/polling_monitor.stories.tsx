import type { Meta, StoryObj } from "@storybook/react-vite"

import { delay, http, HttpResponse } from "msw"
import { Toaster } from "sonner"
import { PollingMonitor } from "./polling_monitor"
import { MOCK_MODEL } from "@/test/handlers"

const meta = {
  title: "Polling Monitor",
  component: PollingMonitor,
  parameters: {
    layout: "centered"
  },
  decorators: [
    (Story) => (
      <div>
        <Story />
        <Toaster />
      </div>
    )
  ],
  args: {}
} satisfies Meta<typeof PollingMonitor>

export default meta
type Story = StoryObj<typeof meta>

/**
 * This story simulates the polling failing and never recovering.
 */
export const Default: Story = {
  args: {
    timeoutError: 5_000,
    timeoutWarning: 1_000
  },
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => HttpResponse.json(MOCK_MODEL), { once: true }),
        http.get("/api/model", async () => {
          await delay(3_000)
          return HttpResponse.error()
        })
      ]
    }
  }
}

/**
 * This story simulates polling recovering while the warning toast is displayed.
 */
export const RecoveryAfterWarn: Story = {
  args: {
    timeoutError: 5_000,
    timeoutWarning: 1_000
  },
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => HttpResponse.json(MOCK_MODEL), { once: true }),
        http.get(
          "/api/model",
          async () => {
            return HttpResponse.error()
          },
          { once: true }
        ),

        http.get("/api/model", async () => {
          await delay(3_000)
          return HttpResponse.json(MOCK_MODEL)
        })
      ]
    }
  }
}

/**
 * This story simulates polling recovering while the error dialog is displayed.
 */
export const RecoveryAfterError: Story = {
  args: {
    timeoutError: 5_000,
    timeoutWarning: 1_000
  },
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => HttpResponse.json(MOCK_MODEL), { once: true }),
        http.get(
          "/api/model",
          async () => {
            return HttpResponse.error()
          },
          { once: true }
        ),
        http.get(
          "/api/model",
          async () => {
            await delay(3_000)
            return HttpResponse.error()
          },
          { once: true }
        ),
        http.get("/api/model", async () => {
          await delay(3_000)
          return HttpResponse.json(MOCK_MODEL)
        })
      ]
    }
  }
}

/**
 * This story simulates polling always succeeding. The warning and errors should never be shown.
 */
export const OnlySuccess: Story = {
  args: {
    timeoutError: 5_000,
    timeoutWarning: 1_000
  },
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => {
          await delay(3_000)
          return HttpResponse.json(MOCK_MODEL)
        })
      ]
    }
  }
}
