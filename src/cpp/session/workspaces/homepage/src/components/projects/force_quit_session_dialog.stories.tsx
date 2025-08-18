import type { Meta, StoryObj } from "@storybook/react-vite"
import { delay, http, HttpResponse } from "msw"
import { Toaster } from "sonner"
import { ForceQuitSessionDialog } from "./force_quit_session_dialog"
import { MOCK_API_MODEL, MOCK_MODEL } from "@/test/handlers"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Projects Tab/Session Details Dialog/Force Quit Session Dialog",
  component: ForceQuitSessionDialog,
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
  args: {
    session: MOCK_MODEL.sessions[0]
  }
} satisfies Meta<typeof ForceQuitSessionDialog>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)),
        http.get("/api/kill_sessions", async () => {
          await delay(1_000)
          return HttpResponse.json({ success: true })
        })
      ]
    }
  }
}

export const Loading: Story = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)),
        http.get("/api/kill_sessions", () => delay("infinite"))
      ]
    }
  }
}

export const Error: Story = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)),
        http.get("/api/kill_sessions", async () => {
          await delay(1_000)
          return HttpResponse.error()
        })
      ]
    }
  }
}
