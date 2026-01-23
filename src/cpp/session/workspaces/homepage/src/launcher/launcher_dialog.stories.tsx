import type { Meta, StoryObj } from "@storybook/react-vite"

import { delay, http, HttpResponse } from "msw"
import { Toaster } from "sonner"
import { LauncherDialog } from "./launcher_dialog"
import { createLauncherStore } from "./launcher_store"
import { LauncherStoreContext } from "./launcher_store_provider"
import { MOCK_GET_INFO, MOCK_MODEL, TEST_ACCOUNTS, TEST_INSTANCES, TEST_ROLE_ARNS, TEST_ROLES } from "@/test/handlers"
import type { InfoResult } from "@/lib/api/launcher_types"
import { CredentialsProvider } from "@/credentials/credentials_provider"
import { Button } from "@/components/ui/button"
import { JupyterLab, JupyterNotebook, Positron, RStudio, VSCode, Workbenches, type Workbench } from "@/lib/workbenches"
import { zodSchemaGetInfoResult, type ZodWorkbenchInfo } from "@/lib/api/launcher_schemas"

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

const baseInfo = (setInfo?: (info: InfoResult) => InfoResult) => {
  const result = structuredClone(MOCK_GET_INFO)
  result.workbenches["VS Code"].allow_insecure_context = true
  result.workbenches.Positron.allow_insecure_context = true
  setInfo?.(result)
  return zodSchemaGetInfoResult.parse(result)
}

const successfulHandlers = ({
  aws,
  databricks,
  snowflake
}: Partial<{ aws: boolean; databricks: boolean; snowflake: boolean }>) => [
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
  http.get(
    "/api/model",
    async () => {
      return HttpResponse.json(MOCK_MODEL)
    },
    { once: true }
  ),
  http.get("/api/model", async () => {
    await delay(30_000)
    return HttpResponse.json(MOCK_MODEL)
  })
]

export const Default: Story = {
  args: {
    open: true,
    launcherInfo: baseInfo((info) => {
      // add some images to the kubernetes cluster
      const workbenches: Record<Workbench, ZodWorkbenchInfo> = {
        [JupyterLab]: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: false
        },
        [JupyterNotebook]: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: false
        },
        [Positron]: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: false
        },
        [RStudio]: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: false
        },
        [VSCode]: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: false
        }
      }
      const kubernetesCluster = info.clusters.find((c) => c.name === "Kubernetes")
      if (kubernetesCluster) {
        kubernetesCluster.images = [
          {
            image: "rstudio/r-session:latest",
            workbenches
          },
          {
            image: "rstudio/r-session-complete:latest",
            workbenches
          },
          {
            image: "rstudio/positron-session:latest",
            workbenches
          }
        ]
      }
      return info
    })
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({ aws: true, databricks: true, snowflake: true }),
        http.post("/api/new_session_url", () => HttpResponse.json({})),
        http.post("/api/launcher/launch_session", () => HttpResponse.json({}))
      ]
    }
  }
}

export const ForbidInsecure: Story = {
  args: {
    open: true,
    launcherInfo: baseInfo((info) => {
      let wbDefaults = info.workbenches.VSCode
      if (wbDefaults) {
        wbDefaults.allow_insecure_context = false
      }
      wbDefaults = info.workbenches.Positron
      if (wbDefaults) {
        wbDefaults.allow_insecure_context = false
      }
      return info
    })
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true
        })
      ]
    }
  }
}

export const DisabledProfiles: Story = {
  args: {
    open: true,
    launcherInfo: baseInfo((info) => {
      const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
      if (lim) {
        lim.defaultValue = "1"
        lim.maxValue = "2"
      }
      return info
    })
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true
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
    launcherInfo: baseInfo((info) => {
      const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
      if (lim) {
        lim.defaultValue = "1"
        lim.maxValue = "2"
      }
      return info
    })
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
          snowflake: true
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
    launcherInfo: baseInfo((info) => {
      const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
      if (lim) {
        lim.defaultValue = "1"
        lim.maxValue = "2"
      }
      return info
    })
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
          snowflake: true
        })
      ]
    }
  }
}

export const OneCluster: Story = {
  args: {
    launcherInfo: baseInfo((info) => {
      info.clusters = [info.clusters[1]]
      return info
    })
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({
          aws: true,
          databricks: true,
          snowflake: true
        })
      ]
    }
  }
}

export const StartSession: Story = {
  args: {
    launcherInfo: baseInfo()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({ aws: true, databricks: true, snowflake: true }),
        http.post("/api/new_session_url", () => HttpResponse.json({})),
        http.post("/api/launcher/launch_session", () => HttpResponse.json({}))
      ]
    }
  }
}

export const StartSessionLoading: Story = {
  args: {
    launcherInfo: baseInfo()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({ aws: true, databricks: true, snowflake: true }),
        http.post("/api/new_session_url", () => delay("infinite")),
        http.post("/api/launcher/launch_session", () => delay("infinite"))
      ]
    }
  }
}

export const StartSessionFailed: Story = {
  args: {
    launcherInfo: baseInfo()
  },
  parameters: {
    msw: {
      handlers: [
        ...successfulHandlers({ aws: true, databricks: true, snowflake: true }),
        http.post("/api/new_session_url", () => HttpResponse.json({})),
        http.post("/api/launcher/launch_session", () => HttpResponse.error())
      ]
    }
  }
}
