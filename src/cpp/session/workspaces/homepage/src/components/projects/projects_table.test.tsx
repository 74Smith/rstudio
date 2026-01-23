import { describe, expect, test, vi } from "vitest"
import userEvent from "@testing-library/user-event"
import { ProjectsTable, type ProjectTableRow } from "./projects_table"
import { act, render } from "@/test/utils"
import { RStudio } from "@/lib/workbenches"

const USED_AT = 61_000
const CREATED_AT = 0

describe("<ProjectsTable />", () => {
  test("initial sort order is descending lastUsed, or newest to oldest with undefined being newer", async () => {
    vi.setSystemTime(60 * 10_000)

    // Each session will have a number prepended to its name.
    // This number will also be used to offset its `usedAt` and `createdAt` values.
    // This will give us unique values to verify that sorting works correctly.
    // The data will not be ordered chronologically, so we can test the default sorting functionality.
    const data: ProjectTableRow[] = [
      {
        id: "ca23f9d6",
        type: "session",
        url: "http://localhost:3040/s/5a7766ae9dc1bca23f9d6/",
        sessionName: "1. Positron Pro Session",
        projectId: undefined,
        path: "/home/brice",
        createdAt: CREATED_AT + 1_000 * 60,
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

        sessionName: "2. RStudio Pro Session",
        path: "~/example",
        usedAt: USED_AT + 2_000 * 60,
        createdAt: CREATED_AT + 2_000 * 60,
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
        id: "7f9a6165",
        type: "session",
        url: "http://localhost:3040/s/5a776cfc78a317f9a6165/",
        projectId: undefined,

        sessionName: "5. RStudio Pro Session",
        path: "/home/brice",
        usedAt: USED_AT + 5_000 * 60,
        createdAt: CREATED_AT + 5_000 * 60,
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
        id: "9b92dacf",
        type: "session",
        url: "http://localhost:3040/s/5a776cfc78a319b92dacf/",
        projectId: undefined,

        sessionName: "4. RStudio Pro Session",
        path: "/home/brice",
        usedAt: USED_AT + 4_000 * 60,
        createdAt: CREATED_AT + 4_000 * 60,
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

        sessionName: "6. RStudio Pro Session",
        path: "~/example",
        usedAt: USED_AT + 6_000 * 60,
        createdAt: CREATED_AT + 6_000 * 60,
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

        sessionName: "3. RStudio Pro Session",
        path: "~/example",
        usedAt: USED_AT + 3_000 * 60,
        createdAt: CREATED_AT + 3_000 * 60,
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

        sessionName: "7. RStudio Pro Session",
        path: "~/example",
        usedAt: USED_AT + 7_000 * 60,
        createdAt: CREATED_AT + 7_000 * 60,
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
        id: "1234567891011",
        projectId: "1234567891011",
        ids: new Map([[RStudio, "1234567891011"]]),
        name: "water-quality",
        owner: "Me",
        path: "~/water-quality",
        workbenches: [RStudio],
        lastEditor: RStudio,
        usedAt: 1750807493000
      }
    ]
    const { container, getByRole } = render(<ProjectsTable data={data} />)

    let rows = container.querySelectorAll("tbody tr")
    expect(rows.length).toBe(data.length)

    // Initial sort order: as-is.
    // Note that 4/5 and 3/6 are in the same order as in the original array.
    const expected1 = [
      "(no project)1. Positron Pro Session/home/brice9 minutes agoActiveDetails",
      "(no project)5. RStudio Pro Session/home/brice3 minutes ago5 minutes agoR 4.4.3SuspendedDetails",
      "(no project)4. RStudio Pro Session/home/brice4 minutes ago6 minutes agoR 4.4.3SuspendedDetails",
      "example2. RStudio Pro Session~/example6 minutes ago8 minutes agoR 4.4.3SuspendedMeDetails",
      "6. RStudio Pro Session~/example2 minutes ago4 minutes agoR 4.4.3SuspendedMeDetails",
      "3. RStudio Pro Session~/example5 minutes ago7 minutes agoR 4.4.3SuspendedMeDetails",
      "7. RStudio Pro Session~/example1 minute ago3 minutes agoR 4.4.3SuspendedMeDetails",
      "water-quality Create new session~/water-qualityjust nowMeRemove"
    ]

    expect(Array.from(rows).map((row) => row.textContent)).toEqual(expected1)

    const usedAtHeader = getByRole("columnheader", { name: "Last used" })

    // Click the header to sort by usedAt
    await act(async () => {
      await userEvent.click(usedAtHeader)
    })

    rows = container.querySelectorAll("tbody tr")
    // First sort order: ascending, newest to oldest
    // Note that 4/5 and 3/6 are now in chronological order.
    const expected2 = [
      "water-quality Create new session~/water-qualityjust nowMeRemove",
      "example7. RStudio Pro Session~/example1 minute ago3 minutes agoR 4.4.3SuspendedMeDetails",
      "6. RStudio Pro Session~/example2 minutes ago4 minutes agoR 4.4.3SuspendedMeDetails",
      "3. RStudio Pro Session~/example5 minutes ago7 minutes agoR 4.4.3SuspendedMeDetails",
      "2. RStudio Pro Session~/example6 minutes ago8 minutes agoR 4.4.3SuspendedMeDetails",
      "(no project)5. RStudio Pro Session/home/brice3 minutes ago5 minutes agoR 4.4.3SuspendedDetails",
      "(no project)4. RStudio Pro Session/home/brice4 minutes ago6 minutes agoR 4.4.3SuspendedDetails",
      "(no project)1. Positron Pro Session/home/brice9 minutes agoActiveDetails"
    ]
    expect(Array.from(rows).map((row) => row.textContent)).toEqual(expected2)

    await act(async () => {
      await userEvent.click(usedAtHeader)
    })

    rows = container.querySelectorAll("tbody tr")
    // Inverse sort order: descending, oldeest to newest
    // Note that this is the inverse of the previous order
    const expected3 = [
      "(no project)1. Positron Pro Session/home/brice9 minutes agoActiveDetails",
      "(no project)4. RStudio Pro Session/home/brice4 minutes ago6 minutes agoR 4.4.3SuspendedDetails",
      "(no project)5. RStudio Pro Session/home/brice3 minutes ago5 minutes agoR 4.4.3SuspendedDetails",
      "example2. RStudio Pro Session~/example6 minutes ago8 minutes agoR 4.4.3SuspendedMeDetails",
      "3. RStudio Pro Session~/example5 minutes ago7 minutes agoR 4.4.3SuspendedMeDetails",
      "6. RStudio Pro Session~/example2 minutes ago4 minutes agoR 4.4.3SuspendedMeDetails",
      "7. RStudio Pro Session~/example1 minute ago3 minutes agoR 4.4.3SuspendedMeDetails",
      "water-quality Create new session~/water-qualityjust nowMeRemove"
    ]
    expect(Array.from(rows).map((row) => row.textContent)).toEqual(expected3)
  })
  test("remove project control visibility - can be hidden by parameter", () => {
    const data: ProjectTableRow[] = [
      {
        type: "project",
        id: "1234567891011",
        projectId: "1234567891011",
        ids: new Map([[RStudio, "1234567891011"]]),
        name: "water-quality",
        owner: "Me",
        path: "~/water-quality",
        workbenches: [RStudio],
        lastEditor: RStudio,
        usedAt: 1750807493000
      }
    ]
    const { container } = render(<ProjectsTable data={data} showRemoveProjects={false} />)

    const rows = container.querySelectorAll("tbody tr")
    const expected = ["water-quality Create new session~/water-qualityjust nowMe"]
    expect(Array.from(rows).map((row) => row.textContent)).toEqual(expected)
  })
})
