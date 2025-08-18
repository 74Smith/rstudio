import type { Meta, StoryObj } from "@storybook/react-vite"
import { http, HttpResponse } from "msw"
import { JobDetails } from "./job_details"
import { MOCK_JOB_INFO } from "@/test/handlers"
import { zodSchemaJobInfo } from "@/lib/api/schemas"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Job Details/Job Details",
  component: JobDetails,
  parameters: {
    layout: "centered"
  },
  args: {
    job: zodSchemaJobInfo.parse(MOCK_JOB_INFO)
  }
} satisfies Meta<typeof JobDetails>

export default editorMeta
type SessionDetailsStory = StoryObj<typeof editorMeta>

const successfulHandlers = (job = MOCK_JOB_INFO) => [
  http.post("/api/get_job", async () => {
    return HttpResponse.json({ job })
  })
]

export const Default: SessionDetailsStory = {
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}
