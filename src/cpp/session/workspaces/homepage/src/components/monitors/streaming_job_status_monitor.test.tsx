import { http, HttpResponse } from "msw"
import { describe, expect, test } from "vitest"
import { StreamingJobStatusMonitor } from "./streaming_job_status_monitor"
import { useJobInfoList, useJobInfoListIds, useModel } from "@/lib/api/queries"
import { MOCK_API_MODEL } from "@/test/handlers"
import { MOCK_API_JOBS } from "@/test/mocks"
import { server } from "@/test/server"
import { render, waitFor } from "@/test/utils"

const CompUseModel = () => {
  const { data: model } = useModel()

  return (
    <div>
      <StreamingJobStatusMonitor />

      <div>
        {model?.jobs.map((job, index) => {
          return (
            <div key={index}>
              {job.id}-{job.status}-{job.statusMessage}
            </div>
          )
        })}
      </div>
    </div>
  )
}

describe("StreamingJobStatusMonitor", () => {
  test("should update job status correctly", async () => {
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json({
          ...MOCK_API_MODEL,
          jobs: MOCK_API_JOBS // job-1 is in the Running state with no status message
        })
      }),
      http.post("/api/launcher/status_stream", () => {
        // Simulate a streaming job status update for job-1
        return new HttpResponse(
          new ReadableStream({
            start(controller) {
              controller.enqueue(
                new TextEncoder().encode(
                  JSON.stringify({ jobId: "job-1", status: "Finished", statusMessage: "Streaming job is finished" })
                )
              )
              controller.close()
            }
          })
        )
      })
    )

    const { getByText } = render(<CompUseModel />)

    // Starts out Running
    await waitFor(() => {
      const div = getByText("job-1", { exact: false })
      return expect(div.textContent).toEqual("job-1-Running-")
    })

    // Job status update here
    await waitFor(() => {
      const div = getByText("job-1", { exact: false })
      return expect(div.textContent).toEqual("job-1-Finished-Streaming job is finished")
    })
  })
})

const CompUseJobInfoList = () => {
  const { data } = useJobInfoList(["foo"], { enabled: true })

  return (
    <div>
      <StreamingJobStatusMonitor />

      <div>
        {data?.map((job, index) => {
          return (
            <div key={index}>
              {job.id}-{job.status}-{job.statusMessage}
            </div>
          )
        })}
      </div>
    </div>
  )
}

describe("StreamingJobStatusMonitor with useJobInfoList", () => {
  test("should update job status correctly", async () => {
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json({
          ...MOCK_API_MODEL,
          jobs: MOCK_API_JOBS // job-1 is in the Running state with no status message
        })
      }),
      http.post("/api/launcher/get_jobs", () => {
        return HttpResponse.json({
          ...MOCK_API_MODEL,
          jobs: MOCK_API_JOBS // job-1 is in the Running state with no status message
        })
      }),
      http.post("/api/launcher/status_stream", () => {
        // Simulate a streaming job status update for job-1
        return new HttpResponse(
          new ReadableStream({
            start(controller) {
              controller.enqueue(
                new TextEncoder().encode(
                  JSON.stringify({ jobId: "job-1", status: "Finished", statusMessage: "Streaming job is finished" })
                )
              )
              controller.close()
            }
          })
        )
      })
    )

    const { getByText } = render(<CompUseJobInfoList />)

    // Job status is finished
    await waitFor(() => {
      const div = getByText("job-1", { exact: false })
      return expect(div.textContent).toEqual("job-1-Finished-Streaming job is finished")
    })
  })
})

const CompUseJobInfoListIds = () => {
  const { data } = useJobInfoListIds(["foo"], { enabled: true })

  return (
    <div>
      <StreamingJobStatusMonitor />

      <div>
        {data?.map((job, index) => {
          return (
            <div key={index}>
              {job.id}-{job.status}-{job.statusMessage}
            </div>
          )
        })}
      </div>
    </div>
  )
}

describe("StreamingJobStatusMonitor with useJobInfoListIds", () => {
  test("should update job status correctly", async () => {
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json({
          ...MOCK_API_MODEL,
          jobs: MOCK_API_JOBS // job-1 is in the Running state with no status message
        })
      }),
      http.post("/api/launcher/get_job", () => {
        return HttpResponse.json({
          ...MOCK_API_MODEL,
          job: MOCK_API_JOBS[0] // job-1 is in the Running state with no status message
        })
      }),
      http.post("/api/launcher/status_stream", () => {
        // Simulate a streaming job status update for job-1
        return new HttpResponse(
          new ReadableStream({
            start(controller) {
              controller.enqueue(
                new TextEncoder().encode(
                  JSON.stringify({ jobId: "job-1", status: "Finished", statusMessage: "Streaming job is finished" })
                )
              )
              controller.close()
            }
          })
        )
      })
    )

    const { getByText } = render(<CompUseJobInfoListIds />)

    // Job status is finished
    await waitFor(() => {
      const div = getByText("job-1", { exact: false })
      return expect(div.textContent).toEqual("job-1-Finished-Streaming job is finished")
    })
  })
})
