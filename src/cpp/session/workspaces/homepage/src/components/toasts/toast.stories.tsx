import type { Meta, StoryObj } from "@storybook/react-vite"
import { ToastComponent } from "./toast_component"

const meta = {
  title: "Toasts",
  component: ToastComponent,
  parameters: {
    layout: "centered"
  },
  args: {}
} satisfies Meta<typeof ToastComponent>

export default meta
type Story = StoryObj<typeof meta>

export const StartingSession: Story = {
  name: "Starting Session",
  args: {
    id: "0",
    title: "Starting Session",
    description: (
      <>
        <span className="inline-block text-posit-blue">Session will open when ready.</span>
        <span className="mt-2 inline-block text-posit-blue">
          Press `ESCAPE` or click "Cancel" to remain on this page.
        </span>
      </>
    ),
    button: {
      label: "Cancel",
      onClick: () => void 0
    }
  }
}
