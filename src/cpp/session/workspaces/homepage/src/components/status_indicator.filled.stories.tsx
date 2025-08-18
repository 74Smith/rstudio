import type { Meta, StoryObj } from "@storybook/react-vite"
import { StatusIndicator } from "./status_indicator"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Status/Filled",
  component: StatusIndicator,
  parameters: {
    layout: "centered"
  },
  args: {
    filled: true,
    dot: false,
    className: "px-2 py-1 rounded-sm"
  },
  tags: ["autodocs"]
} satisfies Meta<typeof StatusIndicator>

export default editorMeta
type StatusStory = StoryObj<typeof editorMeta>

export const Default: StatusStory = {
  args: {
    color: "grey50",
    title: "Idle"
  }
}
export const Pending: StatusStory = {
  args: {
    color: "gold",
    title: "Pending"
  }
}
export const Suspended: StatusStory = {
  args: {
    color: "orange-super-pale",
    title: "Suspended"
  }
}
export const Failure: StatusStory = {
  args: {
    color: "red-orange",
    title: "Failure"
  }
}
export const SuperFailure: StatusStory = {
  args: {
    color: "red",
    title: "Super Failure"
  }
}
export const Active: StatusStory = {
  args: {
    color: "med-blue",
    title: "Active"
  }
}
export const Executing: StatusStory = {
  args: {
    color: "olive",
    title: "Executing"
  }
}
