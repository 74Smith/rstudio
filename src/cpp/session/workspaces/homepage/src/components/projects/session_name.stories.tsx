import type { Meta, StoryObj } from "@storybook/react"
import { http, HttpResponse } from "msw"
import { SessionName } from "./session_name"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Projects Tab/Session Name",
  component: SessionName,
  parameters: {
    layout: "centered"
  },
  args: {
    id: "1b95287f",
    url: "http://workbench.com/s/d5de8cfc78a311b95287f/",
    sessionName: "Positron Session",
    navigationEnabled: true,
    interactionEnabled: true,
    promptRequired: false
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
