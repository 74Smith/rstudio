import type { Meta, StoryObj } from "@storybook/react-vite"
import { SessionDetails } from "./session_details"
import { MOCK_MODEL } from "@/test/handlers"
import { zodSchemaSession } from "@/lib/api/schemas"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Projects Tab/Session Details",
  component: SessionDetails,
  parameters: {
    layout: "centered"
  },
  args: {
    session: zodSchemaSession.parse(MOCK_MODEL.sessions[0])
  }
} satisfies Meta<typeof SessionDetails>

export default editorMeta
type SessionDetailsStory = StoryObj<typeof editorMeta>

export const Default: SessionDetailsStory = {}
