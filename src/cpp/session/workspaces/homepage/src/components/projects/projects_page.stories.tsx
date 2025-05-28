import type { Meta, StoryObj } from "@storybook/react"
import { ProjectsPage } from "./projects_page"
import { delay, http, HttpResponse } from "msw"
import { MOCK_MODEL } from "@/test/handlers"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Projects Tab/Page",
  component: ProjectsPage,
  parameters: {
    layout: "centered"
  },
  args: {}
} satisfies Meta<typeof ProjectsPage>

export default meta
type Story = StoryObj<typeof meta>

const successfulHandlers = (json = MOCK_MODEL) => [
  http.get("/api/model", async ({ request }) => {
    const timestamp = new URL(request.url).searchParams.get("timestamp")
    if (timestamp) {
      await delay(30_000)
    }
    return HttpResponse.json(json)
  })
]

export const Default: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}

export const Fetched: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}

export const Empty: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers({ ...MOCK_MODEL, projects: [], sessions: [] })]
    }
  }
}

export const Loading: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [http.get("/api/model", () => delay("infinite"))]
    }
  }
}

export const Error: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [http.get("/api/model", () => HttpResponse.error())]
    }
  }
}
