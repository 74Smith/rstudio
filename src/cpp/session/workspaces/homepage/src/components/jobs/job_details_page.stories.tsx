import type { Meta, StoryObj } from "@storybook/react-vite"
import { delay, http, HttpResponse } from "msw"
import type z from "zod"
import { JobDetailsPage } from "./job_details_page"
import { MOCK_MODEL } from "@/test/handlers"
import { MOCK_API_JOBS, MOCK_AUDITED_JOB_DETAILS } from "@/test/mocks"
import type { ZodJobResources, ZodJobStatus, zodSchemaJobOutput } from "@/lib/api/schemas"

const meta = {
  title: "Job Details/Details Page",
  component: JobDetailsPage,
  args: { jobId: MOCK_API_JOBS[0].id }
} satisfies Meta<typeof JobDetailsPage>

export default meta
type Story = StoryObj<typeof meta>

const now = Date.now()

const lateHandlers = (timeoutMs: number, removeJob = false) => {
  const activeAfter = Date.now() + timeoutMs
  const activePartial = Date.now() + timeoutMs / 3
  return [
    http.get("/api/model", async ({ request }) => {
      const timestamp = new URL(request.url).searchParams.get("timestamp")
      if (timestamp && timestamp !== "0") {
        await delay(5_000)
      }
      const jobs = structuredClone(MOCK_API_JOBS)
      let status: ZodJobStatus = "Pending"
      if (Date.now() > activeAfter) {
        status = "Finished"
      } else if (Date.now() > activePartial) {
        status = "Running"
      }
      jobs[0].status = status
      jobs[0].tags = [...MOCK_API_JOBS[0].tags, "pwb-audited-job-id:audited-job-id"]
      return HttpResponse.json({
        ...MOCK_MODEL,
        jobs: removeJob && Date.now() > activeAfter ? jobs.slice(1) : jobs
      })
    }),
    http.post("api/server/get_completed_audited_jobs", () => {
      return HttpResponse.json({
        result: true,
        audited_jobs:
          Date.now() < activeAfter
            ? []
            : [
                {
                  ...MOCK_API_JOBS[0],
                  id: "audited-job-id",
                  args: ["--arg1", "value1", "--arg2", "value2"],
                  tags: [...MOCK_API_JOBS[0].tags, "pwb-audited-job:true", "pwb-audited-job-id:audited-job-id"],
                  auditing_status: "completed",
                  status: "Finished"
                }
              ]
      })
    }),
    http.post("api/launcher/get_audited_job", () => {
      const auditing_status = Date.now() < activeAfter ? "running" : "completed"
      const status = auditing_status === "running" ? "Running" : "Finished"
      return HttpResponse.json({
        result: true,
        audited_job: {
          ...MOCK_API_JOBS[0],
          id: "audited-job-id",
          args: ["--arg1", "value1", "--arg2", "value2"],
          tags: [...MOCK_API_JOBS[0].tags, "pwb-audited-job:true", "pwb-audited-job-id:audited-job-id"],
          auditing_status,
          status
        }
      })
    })
  ]
}

const successfulHandlers = () => [
  http.get("/api/model", async ({ request }) => {
    const timestamp = new URL(request.url).searchParams.get("timestamp")
    if (timestamp && timestamp !== "0") {
      await delay(5_000)
    }
    const jobs = structuredClone(MOCK_API_JOBS)
    jobs[0].status = "Running"
    jobs[0].tags = [...MOCK_API_JOBS[0].tags, "pwb-audited-job-id:audited-job-id"]
    return HttpResponse.json({
      ...MOCK_MODEL,
      jobs
    })
  }),
  http.post("api/server/get_completed_audited_jobs", () => {
    return HttpResponse.json({
      result: true,
      audited_jobs: []
    })
  }),
  http.post("api/launcher/get_job", () => {
    return HttpResponse.json({
      result: true,
      job: { ...MOCK_API_JOBS[0], args: ["--arg1", "value1", "--arg2", "value2"] }
    })
  }),
  http.post("api/launcher/get_audited_job", async () => {
    return HttpResponse.json({
      result: true,
      audited_job: {
        ...MOCK_API_JOBS[0],
        id: "audited-job-id",
        args: ["--arg1", "value1", "--arg2", "value2"],
        tags: [...MOCK_API_JOBS[0].tags, "pwb-audited-job:true", "pwb-audited-job-id:audited-job-id"]
      }
    })
  }),
  http.post("api/launcher/get_auditing_details", () => {
    return HttpResponse.json({
      result: true,
      audit_details: { ...MOCK_AUDITED_JOB_DETAILS }
    })
  }),
  http.post("api/launcher/output_stream", () => {
    const stream = new ReadableStream({
      start: async (controller) => {
        let count = 30
        while (count) {
          const outputType = count % 3 ? "stdout" : "stderr"
          const entry: z.input<typeof zodSchemaJobOutput> = {
            jobId: MOCK_API_JOBS[0].id,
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
  http.post("api/launcher/audited_job_output_stream", () => {
    const stream = new ReadableStream({
      start: async (controller) => {
        let count = 10
        while (count) {
          const outputType = count % 3 ? "stdout" : "stderr"
          const entry: z.input<typeof zodSchemaJobOutput> = {
            output: `audited [${outputType}] count: ${count.toString(16)}\nnew line\n`,
            outputType
          }
          count--
          controller.enqueue(new TextEncoder().encode(JSON.stringify(entry) + "\n"))
          await new Promise((resolve) => setTimeout(resolve, 40))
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
            jobId: MOCK_API_JOBS[0].id,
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
      handlers: [...successfulHandlers()]
    }
  }
}

export const Loading: Story = {
  parameters: {
    msw: {
      handlers: [http.post("api/launcher/get_audited_job", () => delay("infinite")), ...successfulHandlers()]
    }
  }
}

export const Error: Story = {
  parameters: {
    msw: {
      handlers: [http.post("api/launcher/get_audited_job", () => HttpResponse.error()), ...successfulHandlers()]
    }
  }
}

export const LoadingOutputStream: Story = {
  parameters: {
    msw: {
      handlers: [http.post("api/launcher/audited_job_output_stream", () => delay("infinite")), ...successfulHandlers()]
    }
  }
}

export const ErrorOutputStream: Story = {
  parameters: {
    msw: {
      handlers: [
        http.post("api/launcher/audited_job_output_stream", () => HttpResponse.error()),
        ...successfulHandlers()
      ]
    }
  }
}

export const LoadingUtilizationStream: Story = {
  parameters: {
    msw: {
      handlers: [
        http.post("api/launcher/resource_utilization_stream", () => delay("infinite")),
        ...successfulHandlers()
      ]
    }
  }
}

export const ErrorUtilizationStream: Story = {
  parameters: {
    msw: {
      handlers: [
        http.post("api/launcher/resource_utilization_stream", () => HttpResponse.error()),
        ...successfulHandlers()
      ]
    }
  }
}

export const ErrorUtilizationAndOutputStream: Story = {
  parameters: {
    msw: {
      handlers: [
        http.post("api/launcher/audited_job_output_stream", () => HttpResponse.error()),
        http.post("api/launcher/resource_utilization_stream", () => HttpResponse.error()),
        ...successfulHandlers()
      ]
    }
  }
}

export const AuditedRunningToFinished: Story = {
  args: { jobId: "audited-job-id" },
  parameters: {
    msw: {
      handlers: [...lateHandlers(20_000), ...successfulHandlers()]
    }
  }
}

export const AuditedJobRemovedAtEnd: Story = {
  args: { jobId: "audited-job-id" },
  parameters: {
    msw: {
      handlers: [...lateHandlers(20_000, true), ...successfulHandlers()]
    }
  }
}

export const AuditedJobStatic: Story = {
  args: { jobId: "audited-job-id" },
  parameters: {
    msw: {
      handlers: [...lateHandlers(0, true), ...successfulHandlers()]
    }
  }
}
