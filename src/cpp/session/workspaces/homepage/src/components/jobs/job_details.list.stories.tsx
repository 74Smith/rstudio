import type { Meta, StoryObj } from "@storybook/react-vite"
import { http, HttpResponse } from "msw"
import { useEffect } from "react"
import { JobDetailsList } from "./job_details"
import { MOCK_JOB_INFO } from "@/test/handlers"
import { useJobInfoList } from "@/lib/api/queries"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Job Details/Job Details List",
  component: JobDetailsList,
  parameters: {
    layout: "centered"
  },
  args: {
    jobs: []
  },
  decorators: [
    () => {
      const { data: jobInfoList, refetch, isPending: jobsPending, isError: jobsError } = useJobInfoList([""])
      useEffect(() => {
        refetch()
      }, [refetch])
      return jobsPending ? (
        <div>Loading jobs...</div>
      ) : jobsError ? (
        <div>Error loading jobs</div>
      ) : (
        <JobDetailsList jobs={jobInfoList} />
      )
    }
  ]
} satisfies Meta<typeof JobDetailsList>

export default editorMeta
type SessionDetailsStory = StoryObj<typeof editorMeta>

const successfulHandlers = (job = MOCK_JOB_INFO) => [
  http.post("/api/launcher/get_jobs", async () => {
    return HttpResponse.json({ jobs: [job], result: true })
  })
]

export const Default: SessionDetailsStory = {
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}
