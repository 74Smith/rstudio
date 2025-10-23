import type { Meta, StoryObj } from "@storybook/react-vite"

import { delay, http, HttpResponse } from "msw"
import { Toaster } from "sonner"
import LauncherClient from "./launcher_client"
import { LauncherDialog } from "./launcher_dialog"
import { createLauncherStore } from "./launcher_store"
import { LauncherStoreContext } from "./launcher_store_provider"
import { MOCK_GET_INFO, MOCK_MODEL, TEST_ACCOUNTS, TEST_INSTANCES, TEST_ROLE_ARNS, TEST_ROLES } from "@/test/handlers"
import type { InfoResult } from "@/lib/api/launcher_types"
import { ApiClient } from "@/lib/api/api_client"
import { CredentialsProvider } from "@/credentials/credentials_provider"
import { Button } from "@/components/ui/button"
import { Workbenches } from "@/lib/workbenches"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Launcher/Launcher Dialog",
  component: LauncherDialog,
  parameters: {
    layout: "centered"
  },
  args: {},
  decorators: [
    (Story) => (
      <CredentialsProvider>
        <Story />
      </CredentialsProvider>
    ),
    (Story) => {
      const store = createLauncherStore()
      store.getState().setWorkbenches([...Workbenches])
      return (
        <LauncherStoreContext.Provider value={store}>
          <Story />
        </LauncherStoreContext.Provider>
      )
    },
    (Story) => {
      return (
        <div>
          <Story />
          <Toaster />
        </div>
      )
    }
  ]
} satisfies Meta<typeof LauncherDialog>

export default meta
type Story = StoryObj<typeof meta>

const baseInfo = () => {
  const result = structuredClone(MOCK_GET_INFO)
  result.workbenches["VS Code"].allow_insecure_context = true
  result.workbenches.Positron.allow_insecure_context = true
  return result
}

const successfulHandlers = ({
  aws,
  databricks,
  snowflake,
  setInfo
}: Partial<{ aws: boolean; databricks: boolean; snowflake: boolean; setInfo?: (info: InfoResult) => InfoResult }>) => [
  http.post("/api/launcher/get_info", () => HttpResponse.json(setInfo ? setInfo(baseInfo()) : baseInfo())),
  http.post("/api/server/aws_roles", () =>
    HttpResponse.json({
      result: true,
      role_arns: !aws ? [] : TEST_ROLE_ARNS()
    })
  ),
  http.post("/api/server/databricks_instances", () =>
    HttpResponse.json({
      result: true,
      instances: !databricks ? [] : TEST_INSTANCES()
    })
  ),
  http.post("/api/server/snowflake_accounts", () =>
    HttpResponse.json({
      result: true,
      accounts: !snowflake ? [] : TEST_ACCOUNTS()
    })
  ),
  http.post("/api/server/snowflake_roles", () =>
    HttpResponse.json({
      result: true,
      roles: !snowflake ? [] : TEST_ROLES(),
      refresh_allowed: true
    })
  ),
  http.get("/api/model", async () => {
    await delay(10_000)
    return HttpResponse.json(MOCK_MODEL)
  })
]

const apiClient = new ApiClient()
const launcherClient = () => {
  const client = new LauncherClient(apiClient)
  client.emptyProjectId = MOCK_MODEL.empty_project_id
  return client
}

export const Default: Story = {
  args: {
    open: true,
    launcherClient: launcherClient()
  },
  parameters: {
    msw: {
      handlers: [...successfulHandlers({ aws: true, databricks: true, snowflake: true })]
    }
  }
}

export const ForbidInsecure: Story = {
  args: {
    open: true,
    launcherClient: launcherClient()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true,
          setInfo: (info) => {
            info.workbenches["VS Code"].allow_insecure_context = false
            info.workbenches.Positron.allow_insecure_context = false
            return info
          }
        })
      ]
    }
  }
}

export const DisabledProfiles: Story = {
  args: {
    open: true,
    launcherClient: launcherClient()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true,
          setInfo: (info) => {
            const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
            if (lim) {
              lim.defaultValue = "1"
              lim.maxValue = "2"
            }
            return info
          }
        })
      ]
    }
  }
}

export const ExistingSessionWithProfile: Story = {
  args: {
    open: true,
    title: "Resume Session",
    trigger: <Button>Resume Session</Button>,
    launcherClient: launcherClient()
  },
  decorators: [
    (Story) => {
      const store = createLauncherStore()

      store.getState().setLauncherSession({
        id: "1234",
        url: "http://example.com/session/1234",
        launch_parameters: {
          cluster: "Kubernetes",
          container_image: "rstudio/session-image",
          default_image: "",
          container_images: [],
          placement_constraints: [],
          queues: [],
          name: "Session Pro",
          resource_limits: [],
          resource_profile: "small"
        }
      })
      store.getState().setWorkbenches([...Workbenches])

      return (
        <LauncherStoreContext.Provider value={store}>
          <Story />
        </LauncherStoreContext.Provider>
      )
    }
  ],
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true,
          setInfo: (info) => {
            const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
            if (lim) {
              lim.defaultValue = "1"
              lim.maxValue = "2"
            }
            return info
          }
        })
      ]
    }
  }
}

export const ExistingSessionCustom: Story = {
  args: {
    open: true,
    title: "Resume Session",
    trigger: <Button>Resume Session</Button>,
    launcherClient: launcherClient()
  },
  decorators: [
    (Story) => {
      const store = createLauncherStore()

      store.getState().setLauncherSession({
        id: "1234",
        url: "http://example.com/session/1234",
        launch_parameters: {
          cluster: "Kubernetes",
          container_image: "rstudio/session-image",
          default_image: "",
          container_images: [],
          placement_constraints: [],
          queues: [],
          name: "Session Pro",
          resource_limits: [
            {
              type: "cpuCount",
              value: "8"
            },
            {
              type: "memory",
              value: "8192"
            }
          ],
          resource_profile: "custom"
        }
      })
      store.getState().setWorkbenches([...Workbenches])

      return (
        <LauncherStoreContext.Provider value={store}>
          <Story />
        </LauncherStoreContext.Provider>
      )
    }
  ],
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true,
          setInfo: (info) => {
            const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
            if (lim) {
              lim.defaultValue = "1"
              lim.maxValue = "2"
            }
            return info
          }
        })
      ]
    }
  }
}

export const OneCluster: Story = {
  args: {
    launcherClient: launcherClient()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true,
          setInfo: (info) => {
            info.clusters = [info.clusters[1]]
            return info
          }
        })
      ]
    }
  }
}

export const StartSession: Story = {
  args: {
    launcherClient: launcherClient()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({ aws: true, databricks: true, snowflake: true }),
        http.post("/api/new_session_url", () => HttpResponse.json({})),
        http.post("/api/launch_session", () => HttpResponse.json({}))
      ]
    }
  }
}

export const StartSessionLoading: Story = {
  args: {
    launcherClient: launcherClient()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({ aws: true, databricks: true, snowflake: true }),
        http.post("/api/new_session_url", () => delay("infinite")),
        http.post("/api/launch_session", () => delay("infinite"))
      ]
    }
  }
}

export const StartSessionFailed: Story = {
  args: {
    launcherClient: launcherClient()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({ aws: true, databricks: true, snowflake: true }),
        http.post("/api/new_session_url", () => HttpResponse.json({})),
        http.post("/api/launch_session", () => HttpResponse.error())
      ]
    }
  }
}
