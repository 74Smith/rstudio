import type { Meta, StoryObj } from "@storybook/react"
import { delay, http, HttpResponse, type JsonBodyType } from "msw"
import { JobsPage } from "./jobs_page"
import { MOCK_MODEL } from "@/test/handlers"
import { MOCK_API_JOBS } from "@/test/mocks"

const meta = {
  title: "Jobs Tab/Page",
  component: JobsPage,
  parameters: {
    layout: "centered"
  },
  args: {}
} satisfies Meta<typeof JobsPage>

export default meta
type Story = StoryObj<typeof meta>

const successfulHandlers = (json: JsonBodyType = MOCK_MODEL) => [
  http.get("/api/model", async ({ request }) => {
    const timestamp = new URL(request.url).searchParams.get("timestamp")
    if (timestamp && timestamp !== "0") {
      await delay(1_000)
    }
    return HttpResponse.json(json)
  }),
  http.post("/api/server/get_completed_audited_jobs", () => {
    return HttpResponse.json({
      result: true,
      audited_jobs: []
    })
  }),
  http.post("api/launcher/status_stream", () => {
    return HttpResponse.json({ jobId: "job1", status: "Finished" })
  })
]

export const Fetched: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers({ ...MOCK_MODEL, jobs: MOCK_API_JOBS })]
    }
  }
}

export const Empty: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers({ jobs: [] })]
    }
  }
}

export const Loading: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => delay("infinite")),
        http.post("/get_completed_audited_jobs", () => delay("infinite"))
      ]
    }
  }
}

export const Error: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", () => HttpResponse.error()),
        http.post("/api/server/get_completed_audited_jobs", () => HttpResponse.error())
      ]
    }
  }
}
