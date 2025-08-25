import type { Meta, StoryObj } from "@storybook/react-vite"
import { expect, within } from "storybook/test"
import { GeneralPage } from "./general_page"
import { SettingsProvider } from "@/lib/settings"
import type { SettingsContextProps } from "@/lib/settings"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Settings/General Page",
  component: GeneralPage,
  decorators: [
    (Story, { args }) => {
      return (
        <SettingsProvider value={(args as { value?: Partial<SettingsContextProps> }).value}>
          <Story />
        </SettingsProvider>
      )
    }
  ]
} satisfies Meta<typeof GeneralPage>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {
  args: {
    value: {
      theme: "system"
    }
  },
  play: async ({ canvasElement }) => {
    const canvas = within(canvasElement)

    // theme selection
    const theme = canvas.queryByLabelText("Theme selection")
    expect(theme).toBeDefined()
    expect(theme).toHaveTextContent("System")
  }
}

export const ForceEnableNotifications: Story = {
  args: {
    value: {
      // these are static overrides
      theme: "system",
      autoJoin: false,
      disableNotifications: false
    }
  }
}

export const PositTheme: Story = {
  args: {
    value: {
      theme: "posit"
    }
  },
  play: async ({ canvasElement }) => {
    const canvas = within(canvasElement)

    // theme selection
    const theme = canvas.queryByLabelText("Theme selection")
    expect(theme).toBeDefined()
    expect(theme).toHaveTextContent("Posit")
  }
}
