import type { Meta, StoryObj } from "@storybook/react"
import { JobDetailsPage } from "./job_details_page"
import { delay, http, HttpResponse, type JsonBodyType } from "msw"
import { MOCK_MODEL } from "@/test/handlers"
import { MOCK_API_JOBS } from "@/test/mocks"
import type { ZodJobResources, zodSchemaJobOutput } from "@/lib/api/schemas"
import type z from "zod"

const meta = {
  title: "Jobs Details/Details Page",
  component: JobDetailsPage,
  args: { jobId: "job-12345" }
} satisfies Meta<typeof JobDetailsPage>

export default meta
type Story = StoryObj<typeof meta>

const now = Date.now()

const successfulHandlers = (json: JsonBodyType = MOCK_MODEL) => [
  http.get("/api/model", async ({ request }) => {
    const timestamp = new URL(request.url).searchParams.get("timestamp")
    if (timestamp && timestamp !== "0") {
      await delay(1_000)
    }
    return HttpResponse.json(json)
  }),
  http.post("api/launcher/get_job", () => {
    return HttpResponse.json({
      result: true,
      job: { ...MOCK_API_JOBS[0], args: ["--arg1", "value1", "--arg2", "value2"] }
    })
  }),
  http.post("api/launcher/output_stream", () => {
    const stream = new ReadableStream({
      start: async (controller) => {
        let count = 30
        while (count) {
          const outputType = count % 3 ? "stdout" : "stderr"
          const entry: z.input<typeof zodSchemaJobOutput> = {
            jobId: "job-12345",
            output: `[${outputType}] count: ${count.toString(16)}\nnew line\n`,
            outputSource: "",
            outputType
          }
          count--
          controller.enqueue(new TextEncoder().encode(JSON.stringify(entry) + "\n"))
          await new Promise((resolve) => setTimeout(resolve, 2_000))
        }
        controller.close()
      }
    })
    return new HttpResponse(stream, {
      headers: { "Content-Type": "text/plain" }
    })
  }),
  http.post("api/launcher/resource_utilization_stream", () => {
    const stream = new ReadableStream({
      start: async (controller) => {
        let count = 100
        while (count) {
          const entry: ZodJobResources = {
            jobId: "job-12345",
            cpuPercent: count % 100,
            cpuTime: Math.floor((Date.now() - now) / 10) / 100,
            virtualMemory: (count % 32) * 1024,
            residentMemory: (32 - (count % 32)) * 1024
          }
          count--
          controller.enqueue(new TextEncoder().encode(JSON.stringify(entry) + "\n"))
          await new Promise((resolve) => setTimeout(resolve, 500))
        }
        controller.close()
      }
    })
    return new HttpResponse(stream, {
      headers: { "Content-Type": "text/plain" }
    })
  })
]

export const Default: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers({ ...MOCK_MODEL, jobs: MOCK_API_JOBS })]
    }
  }
}
