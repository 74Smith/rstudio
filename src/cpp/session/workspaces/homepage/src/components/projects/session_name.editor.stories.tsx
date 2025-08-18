import type { Meta, StoryObj } from "@storybook/react-vite"
import { delay, http, HttpResponse } from "msw"
import { SessionNameEditor } from "./session_name"
import { MOCK_SESSION_ROW } from "./projects_table.stories"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Projects Tab/Session Name/Editor",
  component: SessionNameEditor,
  parameters: {
    layout: "centered"
  },
  args: {
    session: MOCK_SESSION_ROW,
    onEndEditing: () => {
      /* do nothing */
    }
  }
} satisfies Meta<typeof SessionNameEditor>

export default editorMeta
type EditorStory = StoryObj<typeof editorMeta>

const successfulHandlers = () => [
  http.post("/api/set_session_label", async () => {
    return new HttpResponse(null, { status: 200 })
  })
]

export const Editing: EditorStory = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}

export const Loading: EditorStory = {
  args: {},
  parameters: {
    msw: {
      handlers: [http.post("/api/set_session_label", () => delay("infinite"))]
    }
  }
}

export const Error: EditorStory = {
  args: {},
  parameters: {
    msw: {
      handlers: [http.post("/api/set_session_label", () => HttpResponse.error())]
    }
  }
}
