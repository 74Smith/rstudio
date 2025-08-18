import type { Meta, StoryObj } from "@storybook/react-vite"
import { delay, http, HttpResponse } from "msw"
import { SessionDetailsDialog } from "./session_details"
import { MOCK_API_MODEL } from "@/test/handlers"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Projects Tab/Session Details Dialog",
  component: SessionDetailsDialog,
  parameters: {
    layout: "centered"
  },
  args: {
    open: true,
    sessionId: MOCK_API_MODEL.sessions[0].id
  }
} satisfies Meta<typeof SessionDetailsDialog>

export default editorMeta
type SessionDetailsStory = StoryObj<typeof editorMeta>

export const Default: SessionDetailsStory = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)),
        http.post("/api/launcher/get_jobs", () => HttpResponse.json({ jobs: MOCK_API_MODEL.jobs }))
      ]
    }
  }
}

export const Loading: SessionDetailsStory = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)),
        http.post("/api/launcher/get_jobs", () => delay("infinite"))
      ]
    }
  }
}

export const Error: SessionDetailsStory = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)),
        http.post("/api/launcher/get_jobs", () => HttpResponse.error())
      ]
    }
  }
}

export const Empty: SessionDetailsStory = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)),
        http.post("/api/launcher/get_jobs", () => HttpResponse.json({ jobs: [] }))
      ]
    }
  }
}
