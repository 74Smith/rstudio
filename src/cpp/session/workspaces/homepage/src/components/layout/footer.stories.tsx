import type { Meta, StoryObj } from "@storybook/react-vite"

import { Toaster } from "sonner"
import { Footer } from "@/components/layout/footer"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Layout/Footer",
  component: Footer,
  parameters: {
    layout: "fullscreen"
  },
  tags: ["autodocs"],
  args: {
    commit: "1234567890abcdef1234567890abcdef12345678", // pragma: allowlist secret
    copyrightYear: "2025",
    debugBuild: false,
    releaseName: "Sandyland Bluebonnet",
    version: "1.0.0",
    userLimitStatus: -1
  },
  decorators: [
    (Story) => (
      <div className="flex h-screen w-full items-end">
        <Toaster />
        <Story />
      </div>
    )
  ]
} satisfies Meta<typeof Footer>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {}
export const UserLimitError: Story = {
  args: { userLimitStatus: 1 }
}
export const UserLimitWarning: Story = {
  args: { userLimitStatus: 0 }
}
