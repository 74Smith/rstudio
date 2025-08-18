import type { Meta, StoryObj } from "@storybook/react-vite"
import { MOCK_SESSION_ROW } from "./projects_table.stories"
import { SessionNameTitle } from "./session_name"
import { createLauncherStore } from "@/launcher/launcher_store"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"

const titleMeta = {
  title: "Projects Tab/Session Name/Title",
  component: SessionNameTitle,
  parameters: {
    layout: "centered"
  },
  decorators: [
    (Story) => {
      return (
        <LauncherStoreContext.Provider value={createLauncherStore()}>
          <Story />
        </LauncherStoreContext.Provider>
      )
    }
  ],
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
