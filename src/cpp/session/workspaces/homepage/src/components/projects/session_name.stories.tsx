import type { Meta, StoryObj } from "@storybook/react"
import { http, HttpResponse } from "msw"
import { SessionName } from "./session_name"
import { MOCK_SESSION_ROW } from "./projects_table.stories"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Projects Tab/Session Name",
  component: SessionName,
  parameters: {
    layout: "centered"
  },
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
