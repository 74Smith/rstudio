import type { Meta, StoryObj } from "@storybook/react-vite"
import { delay, http, HttpResponse } from "msw"
import { Toaster } from "sonner"
import { Monitor } from "./monitor"
import { ApiClient, ApiClientProvider } from "@/lib/api/api_client"
import type { ZodJob, ZodModel } from "@/lib/api/schemas"
import { SettingsProvider } from "@/lib/settings"
import { MOCK_MODEL } from "@/test/handlers"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"
import { createLauncherStore } from "@/launcher/launcher_store"

const meta = {
  title: "Monitor/Monitor",
  component: Monitor,
  parameters: {
    layout: "centered"
  },
  decorators: [
    (Story) => {
      const apiClient = new ApiClient()
      return (
        <SettingsProvider>
          <Toaster />
          <ApiClientProvider value={apiClient}>
            <LauncherStoreContext.Provider value={createLauncherStore()}>
              <Story />
            </LauncherStoreContext.Provider>
          </ApiClientProvider>
        </SettingsProvider>
      )
    }
  ],
  tags: ["autodocs"]
} satisfies Meta<typeof Monitor>

export default meta
type MonitorStory = StoryObj<typeof meta>

const model = (props: Partial<ZodModel> = {}): ZodModel => ({
  ...structuredClone(MOCK_MODEL),
  ...props
})

const MOCK_JOB: ZodJob = {
  ...MOCK_MODEL.jobs[0],
  exitCode: 1,
  args: ["--test", "value"],
  status: "Finished"
}

const modifiedModel = (props: Partial<ZodModel> = {}, once = false) =>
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
              lastUpdateTime: new Date().getTime()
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
                lastUpdateTime: new Date().getTime()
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
              lastUpdateTime: new Date().getTime()
            },
            {
              ...MOCK_JOB,
              id: "job-2",
              name: "Job 2",
              lastUpdateTime: new Date(Date.now() + 2_000).getTime()
            }
          ]
        })
      ]
    }
  }
}
