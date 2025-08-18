import type { Meta, StoryObj } from "@storybook/react-vite"
import { delay, http, HttpResponse } from "msw"
import { ProjectsPage } from "./projects_page"
import { MOCK_MODEL, MOCK_GET_INFO } from "@/test/handlers"
import { createLauncherStore } from "@/launcher/launcher_store"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"
import { LauncherProvider } from "@/launcher/launcher_provider"
import { RStudio } from "@/lib/workbenches"
// import { mock } from "node:test"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Projects Tab/Page",
  component: ProjectsPage,
  decorators: [
    (Story) => {
      return (
        <LauncherProvider>
          <LauncherStoreContext.Provider value={createLauncherStore()}>
            <Story />
          </LauncherStoreContext.Provider>
        </LauncherProvider>
      )
    }
  ],
  args: {}
} satisfies Meta<typeof ProjectsPage>

export default meta
type Story = StoryObj<typeof meta>

const successfulHandlers = (json = MOCK_MODEL, extraDelay = 0) => [
  http.post("/api/launcher/get_info", () => HttpResponse.json(MOCK_GET_INFO)),
  http.get("/api/model", async ({ request }) => {
    if (extraDelay > 0) {
      await delay(extraDelay)
    }
    const timestamp = new URL(request.url).searchParams.get("timestamp")
    if (timestamp && timestamp !== "0") {
      await delay(1_000)
    }
    return HttpResponse.json(json)
  })
]

const modelWithMissingProj = structuredClone(MOCK_MODEL)
modelWithMissingProj.projects.push({
  path: "/path/is/missing",
  display_name: "",
  id: "88888888",
  last_used: Date.now(),
  name: "What once was",
  canonical_path: "/path/is/missing",
  editors: [RStudio],
  last_editor: RStudio,
  is_shared: false,
  last_used_today: false,
  owner: "gheld",
  workbenches: [RStudio],
  not_found: true
})

export const Default: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers(modelWithMissingProj, 1_000)]
    }
  }
}

export const Fetched: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [...successfulHandlers()]
    }
  }
}

export const Empty: Story = {
  args: {},
  parameters: {
    msw: {
      // return an empty model
      handlers: [...successfulHandlers({ ...MOCK_MODEL, projects: [], sessions: [] })]
    }
  }
}

export const Loading: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [http.get("/api/model", () => delay("infinite"))]
    }
  }
}

// The model API will error, but the query retries forever, so it will always look like it's loading.
export const Error: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [http.get("/api/model", () => HttpResponse.error())]
    }
  }
}

export const Polling: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", function* () {
          let count = 0

          // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
          while (true) {
            if (count === 0) {
              const model = { ...MOCK_MODEL }
              model.sessions = [model.sessions[0]]
              yield HttpResponse.json(model)
            } else if (count === 1) {
              const model = { ...MOCK_MODEL }
              model.sessions = [model.sessions[0]]
              model.sessions[0].activity_state = "suspending"
              yield HttpResponse.json(model)
            } else if (count >= 2) {
              const model = { ...MOCK_MODEL }
              model.sessions = [model.sessions[0]]
              model.sessions[0].activity_state = "suspended"
              yield HttpResponse.json(model)
            }
            count++
          }
        })
      ]
    }
  }
}

declare global {
  interface Window {
    setMockStep?: (step: number) => void
  }
}

let mockStep = 0
if (typeof window !== "undefined") {
  window.setMockStep = (step: number) => {
    mockStep = step
  }
}
export const Suspending: Story = {
  args: {},
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", function* () {
          const model = { ...MOCK_MODEL }
          // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
          while (true) {
            if (mockStep === 0) {
              model.sessions = [model.sessions[0], model.sessions[1], model.sessions[2]]
              model.sessions[0].activity_state = "Active"
              model.sessions[1].activity_state = "Active"
              model.sessions[2].activity_state = "Active"
            } else if (mockStep === 1) {
              model.sessions = [model.sessions[0], model.sessions[1], model.sessions[2]]
              model.sessions[0].activity_state = "suspending"
              model.sessions[1].activity_state = "suspending"
              model.sessions[2].activity_state = "suspending"
            } else if (mockStep >= 2) {
              model.sessions = [model.sessions[0], model.sessions[1], model.sessions[2]]
              model.sessions[0].activity_state = "suspended"
              model.sessions[1].activity_state = "suspended"
              model.sessions[2].activity_state = "suspended"
            }
            yield HttpResponse.json(model)
          }
        })
      ]
    }
  }
}
