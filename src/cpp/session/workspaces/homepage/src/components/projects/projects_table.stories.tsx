import type { Meta, StoryObj } from "@storybook/react-vite"
import { expect, screen, userEvent, within } from "storybook/test"
import { ProjectsTable, type ProjectTableRow, type SessionRow } from "./projects_table"

import { createLauncherStore } from "@/launcher/launcher_store"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Projects Tab/Table",
  component: ProjectsTable,
  parameters: {
    layout: "centered"
  },
  tags: ["autodocs"],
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
} satisfies Meta<typeof ProjectsTable>

export default meta
type Story = StoryObj<typeof meta>

export const MOCK_SESSION_ROW: SessionRow = {
  id: "1",
  type: "session",
  name: "new-hampshire-water-supply",
  sessionName: "tom-session-one",
  path: "/home/user",
  usedAt: 1696156800000,
  createdAt: 1696156800000,
  url: "#",
  workbench: "Positron",
  status: {
    description: "This project is running.",
    interactionEnabled: true,
    name: "running",
    color: "med-blue",
    navigationEnabled: true,
    title: "Active",
    promptRequired: false
  },
  owner: "Alice",
  launch_parameters: {
    cluster: "Local",
    container_image: "",
    default_image: "",
    container_images: [],
    placement_constraints: [],
    queues: [],
    name: "Positron Pro Session",
    resource_limits: [],
    resource_profile: ""
  }
}

const MOCK_PROJECTS: ProjectTableRow[] = [
  MOCK_SESSION_ROW,
  {
    id: "2",
    type: "session",
    name: "new-hampshire-water-supply",
    sessionName: "tom-session-two",
    path: "/home/user",
    usedAt: 1696156800000,
    createdAt: 1696156800000,
    url: "#",
    workbench: "RStudio",
    status: {
      description: "This project is running.",
      interactionEnabled: true,
      name: "running",
      color: "med-blue",
      navigationEnabled: true,
      title: "Active",
      promptRequired: false
    },
    owner: "Carol",
    launch_parameters: {
      cluster: "Local",
      container_image: "",
      default_image: "",
      container_images: [],
      placement_constraints: [],
      queues: [],
      name: "RStudio Pro Session",
      resource_limits: [],
      resource_profile: ""
    }
  },
  {
    id: "3",
    type: "session",
    name: "vermont-slopes",
    sessionName: "tom-session-three",
    path: "/home/user",
    usedAt: 1696156800000,
    createdAt: 1696156800000,
    url: "#",
    workbench: "VS Code",
    status: {
      description: "The session is currently being resumed. Large sessions could take a while to resume.",
      interactionEnabled: true,
      name: "resuming",
      color: "gold",
      navigationEnabled: true,
      title: "Resuming",
      promptRequired: true
    },
    owner: "Bob",
    launch_parameters: {
      cluster: "Local",
      container_image: "",
      default_image: "",
      container_images: [],
      placement_constraints: [],
      queues: [],
      name: "VS Code Session",
      resource_limits: [],
      resource_profile: ""
    }
  },
  {
    id: "4",
    type: "session",
    name: "vermont-slopes",
    sessionName: "tom-session-four",
    path: "/home/user",
    usedAt: 1696156800000,
    createdAt: 1696156800000,
    url: "#",
    workbench: "VS Code",
    status: {
      description: "The session is currently suspending to disk.",
      interactionEnabled: true,
      name: "suspending",
      color: "orange-super-pale",
      navigationEnabled: true,
      title: "Suspending",
      promptRequired: true
    },
    owner: "Dean",
    launch_parameters: {
      cluster: "Local",
      container_image: "",
      default_image: "",
      container_images: [],
      placement_constraints: [],
      queues: [],
      name: "VS Code Session",
      resource_limits: [],
      resource_profile: ""
    }
  }
]

export const Default: Story = {
  args: {
    data: MOCK_PROJECTS
  }
}

export const Visibility: Story = {
  args: {
    data: MOCK_PROJECTS
  },
  play: async ({ canvasElement }) => {
    const canvas = within(canvasElement)

    // Owner Column is visible
    expect(canvas.queryByText("Alice")).toBeDefined()
    expect(canvas.queryByText("Bob")).toBeDefined()
    expect(canvas.queryByText("Carol")).toBeDefined()
    expect(canvas.queryByText("Dean")).toBeDefined()

    // Open the dialog
    const trigger = canvasElement.querySelector("[aria-haspopup='dialog']")
    if (!trigger) {
      throw new Error("Trigger not found")
    }
    await userEvent.click(trigger)

    // Locate the dialog
    const dialog = screen.getByRole("dialog")

    // Locate the owner option
    const ownerOption = within(dialog).getByLabelText<HTMLInputElement>("Owner")

    expect(ownerOption.ariaChecked).toBe("true")
    await userEvent.click(ownerOption)
    expect(ownerOption.ariaChecked).toBe("false")

    // Owner Column is hidden
    expect(canvas.queryByText("Alice")).toBeNull()
    expect(canvas.queryByText("Bob")).toBeNull()
    expect(canvas.queryByText("Carol")).toBeNull()
    expect(canvas.queryByText("Dean")).toBeNull()

    // Dismiss the dialog
    await userEvent.click(canvasElement)
  }
}
