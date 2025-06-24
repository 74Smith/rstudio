import type { Meta, StoryObj } from "@storybook/react"
import { SettingsProvider } from "@/lib/settings/settings_provider"
import { Monitor } from "./monitor"
import { ApiClientProvider } from "@/lib/api/api_client_provider"
import { delay, http, HttpResponse } from "msw"
import type { Model } from "@/lib/api/types"
import { MOCK_MODEL } from "@/test/handlers"
import { Toaster } from "sonner"

const meta = {
  title: "Monitor/Monitor",
  component: Monitor,
  parameters: {
    layout: "centered"
  },
  decorators: [
    (Story) => (
      <SettingsProvider>
        <Toaster />
        <ApiClientProvider>
          <Story />
        </ApiClientProvider>
      </SettingsProvider>
    )
  ],
  tags: ["autodocs"]
} satisfies Meta<typeof Monitor>

export default meta
type MonitorStory = StoryObj<typeof meta>

const model = (props: Partial<Model> = {}): Model => ({
  ...structuredClone(MOCK_MODEL),
  ...props
})

const MOCK_JOB = {
  ...MOCK_MODEL.jobs[0],
  exitCode: 1,
  args: ["--test", "value"],
  status: "Finished"
}

const modifiedModel = (props: Partial<Model> = {}, once = false) =>
  http.get(
    "/api/model",
    async () => {
      await delay(2_000)
      return HttpResponse.json(model(props))
    },
    { once }
  )

let id = 0
const jobHandler = () =>
  http.post("/api/launcher/get_job", () => {
    return HttpResponse.json({
      job: { ...MOCK_JOB, id: `job-${(id++).toString(10)}`, name: `Job ${id.toString(10)}` }
    })
  })

export const AbnormalExit: MonitorStory = {
  parameters: {
    msw: {
      handlers: [
        jobHandler(),
        modifiedModel({
          jobs: [
            {
              ...MOCK_JOB,
              id: "job-1",
              name: "Job 1",
              lastUpdateTime: new Date().toISOString()
            }
          ]
        })
      ]
    }
  }
}

export const MultipleAbnormalExits: MonitorStory = {
  parameters: {
    msw: {
      handlers: [
        jobHandler(),
        modifiedModel(
          {
            jobs: [
              {
                ...MOCK_JOB,
                id: "job-1",
                name: "Job 1",
                lastUpdateTime: new Date().toISOString()
              }
            ]
          },
          true
        ),
        modifiedModel({
          jobs: [
            {
              ...MOCK_JOB,
              id: "job-1",
              name: "Job 2",
              lastUpdateTime: new Date().toISOString()
            },
            {
              ...MOCK_JOB,
              id: "job-2",
              name: "Job 2",
              lastUpdateTime: new Date(Date.now() + 2_000).toISOString()
            }
          ]
        })
      ]
    }
  }
}
