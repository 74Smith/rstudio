import type { Meta, StoryObj } from "@storybook/react-vite"
import { http, HttpResponse } from "msw"
import { AuditedJobDetails } from "./audited_job_details"
import { MOCK_JOB_INFO } from "@/test/handlers"
import { zodSchemaAuditingDetails } from "@/lib/api/schemas"
import { MOCK_AUDITED_JOB, MOCK_AUDITED_JOB_DETAILS } from "@/test/mocks"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "Job Details/Audited Job Details",
  component: AuditedJobDetails,
  args: {
    jobId: MOCK_AUDITED_JOB.id,
    ...zodSchemaAuditingDetails.parse(MOCK_AUDITED_JOB_DETAILS)
  }
} satisfies Meta<typeof AuditedJobDetails>

export default editorMeta
type AuditedJobDetailsStory = StoryObj<typeof editorMeta>

const successfulHandlers = (job = MOCK_JOB_INFO) => [
  http.post("/api/get_job", async () => {
    return HttpResponse.json({ job })
  })
]

export const Default: AuditedJobDetailsStory = {
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}
