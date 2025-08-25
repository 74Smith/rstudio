import type { Meta, StoryObj } from "@storybook/react-vite"

import { delay, http, HttpResponse } from "msw"
import { SessionExpirationTimer } from "../projects/session_expiration/session_expiration_timer"
import { ExpirationMonitor } from "./expiration_monitor"
import { MOCK_MODEL } from "@/test/handlers"
import { createExpirationStore } from "@/lib/api/expiration_store"
import { ExpirationMonitorContext } from "@/lib/api/expiration_provider"
import { VSCode } from "@/lib/workbenches"

const meta = {
  title: "Expiration Monitor",
  component: ExpirationMonitor,
  parameters: {
    layout: "centered"
  },
  decorators: [
    (Story) => {
      const expirationStore = createExpirationStore()
      return (
        <ExpirationMonitorContext.Provider value={expirationStore}>
          <Story />
          <SessionExpirationTimer sessionId={MOCK_MODEL.sessions[0].id} />
        </ExpirationMonitorContext.Provider>
      )
    }
  ],
  args: {}
} satisfies Meta<typeof ExpirationMonitor>

export default meta
type Story = StoryObj<typeof meta>

const model = (changes: Partial<typeof MOCK_MODEL>) => ({ ...structuredClone(MOCK_MODEL), ...changes })

const now = Date.now()

/**
 * This story simulates polling always succeeding. The warning and errors should never be shown.
 */
export const Default: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => {
          await delay(10_000)
          return HttpResponse.json(
            model({
              sessions: [{ ...MOCK_MODEL.sessions[0], workbench: VSCode, created: now }],
              workbench_session_timeout_kill_hours: {
                [VSCode]: 0.04
              }
            })
          )
        }),
        http.post("/api/server/get_last_seen", () => {
          return HttpResponse.json({
            success: true,
            timeouts: [
              {
                sessionId: MOCK_MODEL.sessions[0].id,
                lastSeen: now,
                username: MOCK_MODEL.username
              }
            ]
          })
        })
      ]
    }
  }
}
