import type { Meta, StoryObj } from "@storybook/react-vite"
import { AutoJoinToast } from "./auto_join_toast"

const meta = {
  title: "Toasts / Auto Join",
  component: AutoJoinToast,
  parameters: {
    layout: "centered"
  },
  args: {}
} satisfies Meta<typeof AutoJoinToast>

export default meta
type Story = StoryObj<typeof meta>

export const StartingSession: Story = {
  name: "Starting Session",
  args: {
    id: "0",
    sessionId: "12345"
  }
}
