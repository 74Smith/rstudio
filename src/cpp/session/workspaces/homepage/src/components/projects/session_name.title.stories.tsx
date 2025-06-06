import type { Meta, StoryObj } from "@storybook/react"
import { MOCK_SESSION_ROW } from "./projects_table.stories"
import { SessionNameTitle } from "./session_name"

const titleMeta = {
  title: "Projects Tab/Session Name/Title",
  component: SessionNameTitle,
  parameters: {
    layout: "centered"
  },
  args: {
    session: MOCK_SESSION_ROW,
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
    session: {
      ...titleMeta.args.session,
      status: titleMeta.args.session.status && { ...titleMeta.args.session.status, interactionEnabled: false }
    }
  }
}

export const NavigationDisabled: TitleStory = {
  args: {
    session: {
      ...titleMeta.args.session,
      status: titleMeta.args.session.status && { ...titleMeta.args.session.status, navigationEnabled: false }
    }
  }
}

export const PromptRequired: TitleStory = {
  args: {
    session: {
      ...titleMeta.args.session,
      status: titleMeta.args.session.status && { ...titleMeta.args.session.status, promptRequired: true }
    }
  }
}
