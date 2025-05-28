import type { Meta, StoryObj } from "@storybook/react"

import { LauncherDialog } from "./launcher_dialog"
import LauncherClient from "./launcher_client"
import { ApiClient } from "@/lib/api/api_client"
import type { InfoResult } from "@/lib/api/launcher_types"
import { Button } from "@/components/ui/button"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Launcher/Launcher Dialog",
  component: LauncherDialog,
  parameters: {
    layout: "centered"
  },
  args: {
    defaultOpen: true
  }
} satisfies Meta<typeof LauncherDialog>

export default meta
type Story = StoryObj<typeof meta>

const apiClient = (setup: (client: ApiClient) => void) => {
  const client = new ApiClient({})
  setup(client)
  return client
}

const baseInfo = (): InfoResult => ({
  result: true,
  clusters: [
    {
      supportsContainers: false,
      queues: [],
      config: [
        {
          name: "pamProfile",
          valueType: "string"
        },
        {
          name: "encryptedPassword",
          valueType: "string"
        },
        {
          name: "initializationVector",
          valueType: "string"
        }
      ],
      resourceLimits: [],
      placementConstraints: [],
      resourceProfiles: [],
      name: "Local",
      type: "Local",
      workbenches: {
        RStudio: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        JupyterLab: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        "Jupyter Notebook": {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        "VS Code": {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        Positron: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        }
      },
      images: []
    },
    {
      supportsContainers: true,
      config: [
        {
          name: "secret",
          valueType: "string"
        },
        {
          name: "serviceAccountName",
          valueType: "enum",
          value: "default,rstudio-launcher-rbac"
        }
      ],
      resourceLimits: [
        {
          type: "cpuCount"
        },
        {
          type: "CPU Request"
        },
        {
          type: "memory"
        },
        {
          type: "Memory Request"
        }
      ],
      placementConstraints: [],
      resourceProfiles: [
        {
          name: "default",
          displayName: "Default",
          limits: [
            {
              type: "cpuCount",
              value: "1"
            },
            {
              type: "memory",
              value: "4096"
            },
            {
              type: "AMD GPUs",
              value: "0"
            },
            {
              type: "NVIDIA GPUs",
              value: "0"
            }
          ]
        },
        {
          name: "small",
          displayName: "small",
          limits: [
            {
              type: "cpuCount",
              value: "1"
            },
            {
              type: "memory",
              value: "512"
            },
            {
              type: "AMD GPUs",
              value: "0"
            },
            {
              type: "NVIDIA GPUs",
              value: "0"
            }
          ]
        },
        {
          name: "default-gpu",
          displayName: "default-gpu",
          limits: [
            {
              type: "cpuCount",
              value: "1"
            },
            {
              type: "memory",
              value: "4096"
            },
            {
              type: "AMD GPUs",
              value: "0"
            },
            {
              type: "NVIDIA GPUs",
              value: "1"
            }
          ]
        },
        {
          name: "hugemem",
          displayName: "Huge Memory",
          limits: [
            {
              type: "cpuCount",
              value: "8"
            },
            {
              type: "memory",
              value: "262144"
            },
            {
              type: "AMD GPUs",
              value: "0"
            },
            {
              type: "NVIDIA GPUs",
              value: "0"
            }
          ]
        },
        {
          name: "custom",
          displayName: "Custom"
        }
      ],
      allowUnknownImages: true,
      containersUseHostNetwork: false,
      name: "Kubernetes",
      type: "Kubernetes",
      workbenches: {
        RStudio: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        JupyterLab: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        "Jupyter Notebook": {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        "VS Code": {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        Positron: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        }
      },
      images: [
        {
          image: "rstudio/latest",
          workbenches: {
            RStudio: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            Positron: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            "VS Code": {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            },
            JupyterLab: {
              supports_interactive_sessions: true,
              supports_adhoc_jobs: true
            }
          }
        }
      ]
    },
    {
      supportsContainers: false,
      queues: ["main", "backup"],
      defaultQueue: "not-main",
      config: [],
      resourceLimits: [
        {
          type: "cpuCount",
          defaultValue: "1.000000",
          maxValue: "2.000000"
        },
        {
          type: "memory",
          defaultValue: "512.000000",
          maxValue: "1024.000000"
        }
      ],
      placementConstraints: [],
      resourceProfiles: [
        {
          name: "default",
          displayName: "Default",
          limits: [
            {
              type: "cpuCount",
              value: "1"
            },
            {
              type: "memory",
              value: "1024"
            }
          ]
        },
        {
          name: "small",
          displayName: "small",
          limits: [
            {
              type: "cpuCount",
              value: "1"
            },
            {
              type: "memory",
              value: "512"
            }
          ],
          queue: "backup"
        },
        {
          name: "default-gpu",
          displayName: "default-gpu",
          limits: [
            {
              type: "cpuCount",
              value: "1"
            },
            {
              type: "memory",
              value: "4096"
            }
          ]
        },
        {
          name: "hugemem",
          displayName: "Huge Memory",
          limits: [
            {
              type: "cpuCount",
              value: "8"
            },
            {
              type: "memory",
              value: "262144"
            }
          ]
        },
        {
          name: "custom",
          displayName: "Custom"
        }
      ],
      defaultImage: "default.simg",
      allowUnknownImages: true,
      containersUseHostNetwork: true,
      name: "Slurm",
      type: "Slurm",
      workbenches: {
        RStudio: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        JupyterLab: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        "Jupyter Notebook": {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        "VS Code": {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        },
        Positron: {
          supports_interactive_sessions: true,
          supports_adhoc_jobs: true
        }
      },
      images: []
    }
  ],
  version: {
    major: 2,
    minor: 19,
    patch: 1,
    build: 3,
    revision: "2025-04-24T22:44:22Z.faedb79"
  },
  workbenches: {
    RStudio: {
      default_cluster: "Local",
      default_image: "rstudio/r-session-complete-preview:dev-jammy-daily",
      allow_insecure_context: true,
      lang: {
        name: "R",
        available: true
      }
    },
    JupyterLab: {
      default_cluster: "Local",
      default_image: "",
      allow_insecure_context: true,
      lang: {
        name: "Jupyter",
        available: true
      }
    },
    "Jupyter Notebook": {
      default_cluster: "Local",
      default_image: "",
      allow_insecure_context: true,
      lang: {
        name: "Jupyter",
        available: true
      }
    },
    "VS Code": {
      default_cluster: "Local",
      default_image: "vscode-image",
      lang: {
        name: "code-server",
        available: true
      },
      allow_insecure_context: true
    },
    Positron: {
      default_cluster: "Local",
      default_image: "",
      lang: {
        name: "Positron",
        available: true
      },
      allow_insecure_context: true
    }
  }
})

export const Default: Story = {
  args: {
    launcherClient: new LauncherClient({
      apiClient: apiClient((client) => {
        client.getLauncherInfo = async (): Promise<InfoResult> => {
          return baseInfo()
        }
      }),
      emptyProjectId: "empty-project",
      username: "admin"
    })
  }
}

export const ForbidInsecure: Story = {
  args: {
    launcherClient: new LauncherClient({
      apiClient: apiClient((client) => {
        client.getLauncherInfo = async (): Promise<InfoResult> => {
          const info = baseInfo()
          info.workbenches["VS Code"].allow_insecure_context = false
          info.workbenches.Positron.allow_insecure_context = false
          return info
        }
      }),
      emptyProjectId: "empty-project",
      username: "admin"
    })
  }
}

export const DisabledProfiles: Story = {
  args: {
    launcherClient: new LauncherClient({
      apiClient: apiClient((client) => {
        client.getLauncherInfo = async (): Promise<InfoResult> => {
          const info = baseInfo()
          const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
          if (lim) {
            lim.defaultValue = "1"
            lim.maxValue = "2"
          }
          return info
        }
      }),
      emptyProjectId: "empty-project",
      username: "admin"
    })
  }
}

export const ExistingSessionWithProfile: Story = {
  args: {
    session: {
      id: "1234",
      url: "url",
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
    },
    title: "Resume Session",
    trigger: <Button>Resume Session</Button>,
    launcherClient: new LauncherClient({
      apiClient: apiClient((client) => {
        client.getLauncherInfo = async (): Promise<InfoResult> => {
          const info = baseInfo()
          const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
          if (lim) {
            lim.defaultValue = "1"
            lim.maxValue = "2"
          }
          return info
        }
      }),
      emptyProjectId: "empty-project",
      username: "admin"
    })
  }
}

export const ExistingSessionCustom: Story = {
  args: {
    session: {
      id: "1234",
      url: "url",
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
    },
    title: "Resume Session",
    trigger: <Button>Resume Session</Button>,
    launcherClient: new LauncherClient({
      apiClient: apiClient((client) => {
        client.getLauncherInfo = async (): Promise<InfoResult> => {
          const info = baseInfo()
          const lim = info.clusters[1].resourceLimits?.find((l) => l.type === "cpuCount")
          if (lim) {
            lim.defaultValue = "1"
            lim.maxValue = "2"
          }
          return info
        }
      }),
      emptyProjectId: "empty-project",
      username: "admin"
    })
  }
}

export const OneCluster: Story = {
  args: {
    launcherClient: new LauncherClient({
      apiClient: apiClient((client) => {
        client.getLauncherInfo = async (): Promise<InfoResult> => {
          const info = baseInfo()
          info.clusters = [info.clusters[1]]
          return info
        }
      }),
      emptyProjectId: "empty-project",
      username: "admin"
    })
  }
}

export const StartSession: Story = {
  args: {
    defaultOpen: false,
    launcherClient: new LauncherClient({
      apiClient: apiClient((client) => {
        client.getLauncherInfo = async (): Promise<InfoResult> => {
          return baseInfo()
        }
      }),
      emptyProjectId: "empty-project",
      username: "admin"
    })
  }
}
