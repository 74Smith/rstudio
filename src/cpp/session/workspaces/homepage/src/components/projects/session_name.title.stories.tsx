import type { Meta, StoryObj } from "@storybook/react"
import { SessionNameTitle } from "./session_name"

const titleMeta = {
  title: "Projects Tab/Session Name/Title",
  component: SessionNameTitle,
  parameters: {
    layout: "centered"
  },
  args: {
    id: "1b95287f",
    url: "http://workbench.com/s/d5de8cfc78a311b95287f/",
    sessionName: "Positron Session",
    navigationEnabled: true,
    interactionEnabled: true,
    promptRequired: false,
    onStartEditing: () => {
      /* do nothing */
    }
  }
} satisfies Meta<typeof SessionNameTitle>

export default titleMeta
type TitleStory = StoryObj<typeof titleMeta>

export const Default: TitleStory = {
  args: {}
}

export const InteractionDisabled: TitleStory = {
  args: {
    interactionEnabled: false
  }
}

export const NavigationDisabled: TitleStory = {
  args: {
    navigationEnabled: false
  }
}

export const PromptRequired: TitleStory = {
  args: {
    promptRequired: true
  }
}
