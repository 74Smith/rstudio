import type { Meta, StoryObj } from "@storybook/react-vite"
import { http, HttpResponse } from "msw"
import { SessionName } from "./session_name"
import { MOCK_SESSION_ROW } from "./projects_table.stories"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"
import { createLauncherStore } from "@/launcher/launcher_store"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Projects Tab/Session Name",
  component: SessionName,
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
    session: MOCK_SESSION_ROW
  }
} satisfies Meta<typeof SessionName>

export default editorMeta
type EditorStory = StoryObj<typeof editorMeta>

const successfulHandlers = () => [
  http.post("/api/set_session_label", async () => {
    return new HttpResponse(null, { status: 200 })
  })
]

export const Default: EditorStory = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}
