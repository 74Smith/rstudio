import type { Meta, StoryObj } from "@storybook/react-vite"
import { useQueryClient } from "@tanstack/react-query"
import { delay, http, HttpResponse } from "msw"
import { Toaster } from "sonner"
import { ProjectsActions } from "./projects_actions"
import { createProjectsTableStore } from "./projects_table_store"
import { ProjectsTableStoreContext } from "./projects_table_store_provider"
import { RStudio } from "@/lib/workbenches"
import type { ZodModel } from "@/lib/api/schemas"
import { MOCK_MODEL } from "@/test/handlers"
import { createLauncherStore } from "@/launcher/launcher_store"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Projects Tab/Table Actions",
  component: ProjectsActions,
  parameters: {
    layout: "centered"
  },
  decorators: [
    (Story) => {
      return (
        <LauncherStoreContext.Provider value={createLauncherStore()}>
          <Story />
        </LauncherStoreContext.Provider>
      )
    }
  ],
  args: {}
} satisfies Meta<typeof ProjectsActions>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {
  args: { data: [], projects: [] },
  decorators: [
    (Story) => {
      return <Story />
    }
  ]
}

export const OneRowSelected: Story = {
  args: { data: [], projects: [] },
  decorators: [
    (Story) => {
      const store = createProjectsTableStore()
      store.getState().setRowSelection({ 1: true })
      return (
        <ProjectsTableStoreContext.Provider value={store}>
          <Story />
        </ProjectsTableStoreContext.Provider>
      )
    }
  ],
  parameters: {
    msw: {
      handlers: [
        http.get("/api/suspend_sessions", async () => {
          await delay(1_000)
          HttpResponse.error()
        })
      ]
    }
  }
}

export const TwoRowsSelected: Story = {
  args: { data: [], projects: [] },
  decorators: [
    (Story) => {
      const store = createProjectsTableStore()
      store.getState().setRowSelection({ 1: true, 2: true })
      return (
        <ProjectsTableStoreContext.Provider value={store}>
          <Story />
        </ProjectsTableStoreContext.Provider>
      )
    }
  ]
}

export const SuspendSucceed: Story = {
  name: "Suspend Succeeds",
  args: { data: [], projects: [] },
  decorators: [
    (Story) => {
      const queryClient = useQueryClient()

      // Stub out a session that can be suspended
      queryClient.setQueryData<ZodModel>(["model"], () => {
        return {
          sessions: [{ activity_state: "running", id: "1", workbench: RStudio }]
        } as ZodModel // TODO: Replace with better mock
      })
      const store = createProjectsTableStore()
      store.getState().setRowSelection({ 1: true })
      return (
        <ProjectsTableStoreContext.Provider value={store}>
          <Story />
          <Toaster />
        </ProjectsTableStoreContext.Provider>
      )
    }
  ],
  parameters: {
    msw: {
      handlers: [
        http.get("/api/suspend_sessions", async () => {
          await delay(1_000)
          return HttpResponse.json({})
        })
      ]
    }
  }
}

export const SuspendFailed: Story = {
  name: "Suspend Fails",
  args: { data: [], projects: [] },
  decorators: [
    (Story) => {
      const queryClient = useQueryClient()

      // Stub out a session that can be suspended
      // TODO: Replace with better mock
      queryClient.setQueryData<ZodModel>(["model"], () => {
        return {
          sessions: [
            { activity_state: "running", id: "1", workbench: RStudio },
            { activity_state: "running", id: "2", workbench: RStudio }
          ]
        } as ZodModel
      })
      const store = createProjectsTableStore()
      store.getState().setRowSelection({ 1: true, 2: true })
      return (
        <ProjectsTableStoreContext.Provider value={store}>
          <Story />
          <Toaster />
        </ProjectsTableStoreContext.Provider>
      )
    }
  ],
  parameters: {
    msw: {
      handlers: [
        http.get("/api/suspend_sessions", async () => {
          await delay(1000)
          return HttpResponse.error()
        }),
        http.get("/api/model", async () => {
          await delay(5_000)
          return HttpResponse.json(MOCK_MODEL)
        })
      ]
    }
  }
}

export const QuitSucceed: Story = {
  name: "Quit Succeeds",
  args: { data: [], projects: [] },
  decorators: [
    (Story) => {
      const queryClient = useQueryClient()

      // Stub out a session that can be suspended
      queryClient.setQueryData<ZodModel>(["model"], () => {
        return {
          sessions: [{ activity_state: "running", id: "1", workbench: RStudio }]
        } as ZodModel // TODO: Replace with better mock
      })
      const store = createProjectsTableStore()
      store.getState().setRowSelection({ 1: true })
      return (
        <ProjectsTableStoreContext.Provider value={store}>
          <Story />
          <Toaster />
        </ProjectsTableStoreContext.Provider>
      )
    }
  ],
  parameters: {
    msw: {
      handlers: [
        http.get("/api/shutdown_sessions", async () => {
          await delay(1_000)
          return HttpResponse.json({})
        })
      ]
    }
  }
}

export const QuitFailed: Story = {
  name: "Quit Fails",
  args: { data: [], projects: [] },
  decorators: [
    (Story) => {
      const queryClient = useQueryClient()

      // Stub out a session that can be suspended
      // TODO: Replace with better mock
      queryClient.setQueryData<ZodModel>(["model"], () => {
        return {
          sessions: [
            { activity_state: "running", id: "1", workbench: RStudio },
            { activity_state: "running", id: "2", workbench: RStudio }
          ]
        } as ZodModel
      })
      const store = createProjectsTableStore()
      store.getState().setRowSelection({ 1: true, 2: true })
      return (
        <ProjectsTableStoreContext.Provider value={store}>
          <Story />
          <Toaster />
        </ProjectsTableStoreContext.Provider>
      )
    }
  ],
  parameters: {
    msw: {
      handlers: [
        http.get("/api/shutdown_sessions", async () => {
          await delay(1_000)
          return HttpResponse.error()
        }),
        http.get("/api/model", async () => {
          await delay(5_000)
          return HttpResponse.json(MOCK_MODEL)
        })
      ]
    }
  }
}
