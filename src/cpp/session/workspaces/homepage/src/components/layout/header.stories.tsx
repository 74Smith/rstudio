import type { Meta, StoryObj } from "@storybook/react-vite"
import { userEvent, within, expect } from "storybook/test"
import { Header } from "@/components/layout"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Layout/Header",
  component: Header,
  parameters: {
    layout: "fullscreen"
  },
  tags: ["autodocs"]
} satisfies Meta<typeof Header>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {
  args: {
    active: "Projects"
  }
}
export const ProjectTab: Story = {
  play: async ({ canvasElement }) => {
    const canvas = within(canvasElement)
    const projectsTab = canvas.getByText("Projects")
    //  Click on "Projects" tab
    await userEvent.click(projectsTab)
    //  Assert that the "Projects" tab is active
    expect(projectsTab).toHaveAttribute("data-status", "active")
    expect(projectsTab).toHaveAttribute("aria-current", "page")
  }
}
export const JobsTab: Story = {
  play: async ({ canvasElement }) => {
    const canvas = within(canvasElement)
    const jobsTab = canvas.getByText("Jobs")
    //  Click on "Jabs" tab
    await userEvent.click(jobsTab)
    //  Assert that the "Jabs" tab is active
    expect(jobsTab).toHaveAttribute("data-status", "active")
    expect(jobsTab).toHaveAttribute("aria-current", "page")
  }
}
