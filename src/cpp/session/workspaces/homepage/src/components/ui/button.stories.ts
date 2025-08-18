import type { Meta, StoryObj } from "@storybook/react-vite"
import { expect, fn, userEvent, within } from "storybook/test"

import { Button } from "@/components/ui/button"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "UI/Button",
  component: Button,
  parameters: {
    layout: "centered",
    controls: {
      exclude: ["asChild"]
    }
  },
  tags: ["autodocs"],
  args: { onClick: fn(), children: "Button", variant: "default" },
  argTypes: {
    variant: {
      options: ["default", "destructive", "outline", "secondary", "ghost", "link"],
      control: { type: "select" }
    },
    size: {
      options: ["default", "sm", "lg", "icon"],
      control: { type: "select" }
    }
  }
} satisfies Meta<typeof Button>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {
  args: {}
}

export const Destructive: Story = {
  args: {
    variant: "destructive"
  }
}

export const Outline: Story = {
  args: {
    variant: "outline"
  }
}

export const Secondary: Story = {
  args: {
    variant: "secondary"
  }
}

export const Ghost: Story = {
  args: {
    variant: "ghost"
  }
}

export const Link: Story = {
  args: {
    variant: "link"
  }
}

export const DefaultLarge: Story = {
  args: {
    variant: "default",
    size: "lg"
  }
}

export const DefaultMedium: Story = {
  args: {}
}

export const DefaultSmall: Story = {
  args: {
    variant: "default",
    size: "sm"
  }
}

export const ClickEvents: Story = {
  play: async ({ args, canvasElement }) => {
    const canvas = within(canvasElement)
    const button = canvas.getByRole("button")
    await userEvent.click(button)

    expect(args.onClick).toHaveBeenCalledTimes(1)
  }
}
