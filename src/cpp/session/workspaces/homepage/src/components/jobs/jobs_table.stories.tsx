import type { Meta, StoryObj } from "@storybook/react"

import { MOCK_JOBS } from "@/test/mocks"
import type { JobsTab } from "@/components/layout/header.stories"
import { JobsTable } from "./jobs_table"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Jobs Tab/Table",
  component: JobsTable,
  parameters: {
    layout: "centered"
  },
  tags: ["autodocs"],

  args: {}
} satisfies Meta<typeof JobsTab>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {
  args: {
    data: MOCK_JOBS
  }
}

export const Empty: Story = {
  name: "Empty Table",
  args: {
    data: []
  }
}
