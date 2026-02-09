import type { Meta, StoryObj } from "@storybook/react-vite"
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

export const Default: SessionDetailsStory = {}

export const WithMessage: SessionDetailsStory = {
  args: {
    job: {
      ...zodSchemaJobInfo.parse(MOCK_JOB_INFO),
      statusMessage: "This is a sample message associated with the job."
    }
  }
}
