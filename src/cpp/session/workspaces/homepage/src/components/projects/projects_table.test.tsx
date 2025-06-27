import { act, render } from "@/test/utils"
import { userEvent } from "@storybook/test"
import { describe, expect, test, vi } from "vitest"
import { ProjectsTable, type ProjectTableRow } from "./projects_table"

describe("<ProjectsTable />", () => {
  test("initial sort order is descending lastUsed, or newest to oldest with undefined being newer", async () => {
    vi.setSystemTime(new Date("2025-06-26T16:00:00Z"))

    const data: ProjectTableRow[] = [
      {
        id: "ca23f9d6",
        type: "session",
        url: "http://localhost:3040/s/5a7766ae9dc1bca23f9d6/",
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
        },
        sessionName: "Positron Pro Session",
        path: "/home/brice",
        createdAt: 1750863234924,
        status: {
          name: "running",
          title: "Active",
          description: "The session is running.",
          color: "med-blue",
          promptRequired: false,
          interactionEnabled: true,
          navigationEnabled: true
        },
        workbench: "Positron"
      },
      {
        id: "a8c8f666",
        type: "session",
        url: "http://localhost:3040/s/5a7763c215e55a8c8f666/",
        name: "example",
        projectId: "5a7763c215e55",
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
        },
        sessionName: "RStudio Pro Session",
        path: "~/example",
        usedAt: 1750880175473,
        createdAt: 1750860901536,
        runtime: "R 4.4.3",
        status: {
          name: "suspended",
          title: "Suspended",
          description: "The session is suspended to disk.",
          color: "orange-super-pale",
          promptRequired: true,
          interactionEnabled: true,
          navigationEnabled: true
        },
        projectWorkbenches: ["RStudio"],
        workbench: "RStudio",
        owner: "Me"
      },
      {
        id: "5575d934",
        type: "session",
        url: "http://localhost:3040/s/5a7763c215e555575d934/",
        name: "example",
        projectId: "5a7763c215e55",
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
        },
        sessionName: "RStudio Pro Session",
        path: "~/example",
        usedAt: 1750871334228,
        createdAt: 1750864130131,
        runtime: "R 4.4.3",
        status: {
          name: "suspended",
          title: "Suspended",
          description: "The session is suspended to disk.",
          color: "orange-super-pale",
          promptRequired: true,
          interactionEnabled: true,
          navigationEnabled: true
        },
        projectWorkbenches: ["RStudio"],
        workbench: "RStudio",
        owner: "Me"
      },
      {
        id: "9b92dacf",
        type: "session",
        url: "http://localhost:3040/s/5a776cfc78a319b92dacf/",
        projectId: null,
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
        },
        sessionName: "RStudio Pro Session",
        path: "/home/brice",
        usedAt: 1750869554202,
        createdAt: 1750861529648,
        runtime: "R 4.4.3",
        status: {
          name: "suspended",
          title: "Suspended",
          description: "The session is suspended to disk.",
          color: "orange-super-pale",
          promptRequired: true,
          interactionEnabled: true,
          navigationEnabled: true
        },
        workbench: "RStudio"
      },
      {
        id: "7f9a6165",
        type: "session",
        url: "http://localhost:3040/s/5a776cfc78a317f9a6165/",
        projectId: null,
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
        },
        sessionName: "RStudio Pro Session",
        path: "/home/brice",
        usedAt: 1750869553821,
        createdAt: 1750861402052,
        runtime: "R 4.4.3",
        status: {
          name: "suspended",
          title: "Suspended",
          description: "The session is suspended to disk.",
          color: "orange-super-pale",
          promptRequired: true,
          interactionEnabled: true,
          navigationEnabled: true
        },
        workbench: "RStudio"
      },
      {
        id: "47482af3",
        type: "session",
        url: "http://localhost:3040/s/5a7763c215e5547482af3/",
        name: "example",
        projectId: "5a7763c215e55",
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
        },
        sessionName: "RStudio Pro Session",
        path: "~/example",
        usedAt: 1750869552505,
        createdAt: 1750861524177,
        runtime: "R 4.4.3",
        status: {
          name: "suspended",
          title: "Suspended",
          description: "The session is suspended to disk.",
          color: "orange-super-pale",
          promptRequired: true,
          interactionEnabled: true,
          navigationEnabled: true
        },
        projectWorkbenches: ["RStudio"],
        workbench: "RStudio",
        owner: "Me"
      },
      {
        id: "d69348e2",
        type: "session",
        url: "http://localhost:3040/s/5a7763c215e55d69348e2/",
        name: "example",
        projectId: "5a7763c215e55",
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
        },
        sessionName: "RStudio Pro Session",
        path: "~/example",
        usedAt: 1750868541352,
        createdAt: 1750860908778,
        runtime: "R 4.4.3",
        status: {
          name: "suspended",
          title: "Suspended",
          description: "The session is suspended to disk.",
          color: "orange-super-pale",
          promptRequired: true,
          interactionEnabled: true,
          navigationEnabled: true
        },
        projectWorkbenches: ["RStudio"],
        workbench: "RStudio",
        owner: "Me"
      },
      {
        type: "project",
        id: "5a77629b294dc", // pragma: allowlist secret
        name: "water-quality",
        owner: "Me",
        path: "~/water-quality",
        workbenches: ["RStudio"],
        usedAt: 1750807493000
      }
    ]
    const { container, getByRole } = render(<ProjectsTable data={data} />)

    let rows = container.querySelectorAll("tbody tr")
    expect(rows.length).toBe(data.length)

    // Initial sort order: usedAt descending
    expect(rows[0].querySelector("td:nth-child(5)")?.textContent).toEqual("")
    expect(rows[1].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[2].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[3].querySelector("td:nth-child(5)")?.textContent).toEqual("20 hours ago")
    expect(rows[4].querySelector("td:nth-child(5)")?.textContent).toEqual("22 hours ago")
    expect(rows[5].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[6].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[7].querySelector("td:nth-child(5)")?.textContent).toEqual("1 day ago")

    const usedAtHeader = getByRole("columnheader", { name: "Last used" })

    // Click the header to sort by usedAt
    await act(async () => {
      await userEvent.click(usedAtHeader)
    })

    // The first sort order is descending, so this should reverse the sort order
    rows = container.querySelectorAll("tbody tr")
    expect(rows[7].querySelector("td:nth-child(5)")?.textContent).toEqual("")
    expect(rows[6].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[5].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[4].querySelector("td:nth-child(5)")?.textContent).toEqual("20 hours ago")
    expect(rows[3].querySelector("td:nth-child(5)")?.textContent).toEqual("22 hours ago")
    expect(rows[2].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[1].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[0].querySelector("td:nth-child(5)")?.textContent).toEqual("1 day ago")

    await act(async () => {
      await userEvent.click(usedAtHeader)
    })

    // The first sort order is descending, so this should make the initial sort order
    rows = container.querySelectorAll("tbody tr")
    expect(rows[0].querySelector("td:nth-child(5)")?.textContent).toEqual("")
    expect(rows[1].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[2].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[3].querySelector("td:nth-child(5)")?.textContent).toEqual("20 hours ago")
    expect(rows[4].querySelector("td:nth-child(5)")?.textContent).toEqual("22 hours ago")
    expect(rows[5].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[6].querySelector("td:nth-child(5)")?.textContent).toEqual("23 hours ago")
    expect(rows[7].querySelector("td:nth-child(5)")?.textContent).toEqual("1 day ago")
  })
})
