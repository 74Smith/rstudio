import { describe, expect, test } from "vitest"
import { mapModelToSessions, mergeProjects } from "./utils"
import type { ProjectRow } from "./projects_table"
import { zodSchemaModel, type ZodRecentProject } from "@/lib/api/schemas"
import { Positron, RStudio, VSCode } from "@/lib/workbenches"
import { MOCK_MODEL } from "@/test/handlers"

describe("mapModelToSessions", () => {
  test.each([
    { file: "abnormal_exits.json", obj: [] },
    {
      file: "jupyter.json",
      obj: [
        {
          createdAt: 1641406895974,
          path: "/home/at",
          id: "7bbc5cc5",
          name: undefined,
          owner: undefined,
          runtime: undefined,
          sessionName: "JupyterLab Session",
          status: {
            description: "",
            interactionEnabled: true,
            name: "launching",
            navigationEnabled: false,
            title: "Launching"
          },
          usedAt: undefined,
          workbench: "JupyterLab"
        }
      ]
    },
    {
      file: "launcher_kubernetes.json",
      obj: [
        {
          createdAt: 1648689773019,
          path: "~",
          id: "e51df78a",
          name: undefined,
          owner: undefined,
          runtime: "R 4.1.0",
          sessionName: "RStudio Pro Session",
          status: {
            description: "",
            interactionEnabled: true,
            name: "launching",
            navigationEnabled: false,
            title: "Launching"
          },
          usedAt: 1648690010318,
          workbench: "RStudio"
        }
      ]
    },
    {
      file: "launcher.json",
      obj: [
        {
          createdAt: 1636755483282,
          path: "~",
          id: "209a3849",
          name: undefined,
          owner: undefined,
          runtime: "R 4.1.2",
          sessionName: "RStudio Pro Session",
          status: {
            description: "",
            interactionEnabled: true,
            name: "launching",
            navigationEnabled: false,
            title: "Launching"
          },
          usedAt: 1636755483992,
          workbench: "RStudio"
        }
      ]
    },
    { file: "lsf.json", obj: [] },
    {
      file: "no_workbenches.json",
      obj: [
        {
          createdAt: Date.parse("2022-03-31T01:22:53.019Z"),
          path: "~",
          id: "e51df78a",
          name: undefined,
          owner: undefined,
          runtime: "R 4.1.0",
          sessionName: "RStudio Pro Session",
          status: {
            description: "",
            interactionEnabled: true,
            name: "launching",
            navigationEnabled: false,
            title: "Launching"
          },
          usedAt: 1648690010318,
          workbench: "RStudio"
        }
      ]
    },
    {
      file: "non_launcher.json",
      obj: [
        {
          createdAt: 1638309013156,
          path: "~",
          id: "298842fc",
          name: undefined,
          owner: undefined,
          runtime: "R 4.1.2",
          sessionName: "~",
          status: {
            description: "The session is suspended to disk.",
            interactionEnabled: true,
            name: "suspended",
            navigationEnabled: true,
            title: "Suspended"
          },
          usedAt: 1638309013962,
          workbench: "RStudio"
        }
      ]
    },
    {
      file: "r_and_vs.json",
      obj: [
        {
          createdAt: 1638382355176,
          //   createdAt: "12/1/2021, 1:12:35 PM",
          path: "/home/temp1",
          id: "f3cf6ee6",
          name: undefined,
          owner: undefined,
          runtime: undefined,
          sessionName: "VS Code Session",
          status: {
            description: "The session is running.",
            interactionEnabled: true,
            name: "running",
            navigationEnabled: true,
            title: "Active"
          },
          usedAt: undefined,
          workbench: "VS Code"
        },
        {
          createdAt: 1638391649648,
          path: "~",
          id: "0cc58a30",
          name: undefined,
          owner: undefined,
          runtime: "R 4.1.2",
          sessionName: "RStudio Pro Session",
          status: {
            description: "The session is suspended to disk (1 MB).",
            interactionEnabled: true,
            name: "suspended",
            navigationEnabled: true,
            title: "Suspended"
          },
          usedAt: 1638391656687,
          workbench: "RStudio"
        }
      ]
    }
    // { file: "resume_session.json", obj: [] } TODO: this is an array of objects
  ])(`$file should map model to sessions correctly`, ({ file, obj }) => {
    // eslint-disable-next-line @typescript-eslint/no-unsafe-assignment, @typescript-eslint/no-require-imports
    const f = require(`../../../../www-sources/test_resources/model/${file}`)
    const g = zodSchemaModel.parse(f)
    const sessions = mapModelToSessions(g)
    expect(sessions.rows).toMatchObject(obj)
  })

  test('replace legacy "Me" with model user', () => {
    const model = structuredClone(MOCK_MODEL)

    model.projects[0].owner = "Me"

    const sessions = mapModelToSessions(model)
    expect(sessions.projects[0].owner).toBe(model.username)
  })
})

describe("merge projects", () => {
  test("merge projects nominal", () => {
    const projectA: ProjectRow = {
      createdAt: 1,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 1000,
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 0,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      createdAt: 1000,
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: 1,
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [RStudio, VSCode, Positron],
      lastEditor: VSCode,
      shared: true,
      owner: "other",
      ids: new Map([
        [RStudio, "12345"],
        ["Extension", "54321"]
      ]),
      type: "project",
      notFound: false
    })
  })
  test("merge projects, both not found", () => {
    const projectA: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project",
      notFound: true
    }
    const projectB: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 0,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project",
      notFound: true
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: undefined,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project",
      notFound: true
    })
  })
  test("merge projects, one not found", () => {
    const projectA: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 0,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project",
      notFound: true
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: undefined,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project",
      notFound: false
    })
  })
  test("merge projects, both missing createdAt", () => {
    const projectA: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 0,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project"
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: undefined,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })
  })
  test("merge projects, source missing createdAt", () => {
    const projectA: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      createdAt: 1000,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 0,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project"
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: 1000,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })
  })
  test("merge projects, alternate missing createdAt", () => {
    const projectA: ProjectRow = {
      createdAt: 1500,
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 0,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project"
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: 1500,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })
  })

  test("merge projects, missing usedAt", () => {
    const projectA: ProjectRow = {
      createdAt: 1000,
      path: "~/to/dir",
      name: "My Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      createdAt: 1,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 0,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project"
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: 1,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })
  })
  test("merge shared project, display name takes precedence", () => {
    const projectA: ProjectRow & { displayName?: string } = {
      createdAt: 1000,
      path: "~/to/dir",
      name: "My Project",
      displayName: "Renamed Project",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      createdAt: 1,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 100,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project"
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: 1,
      path: "~/to/dir",
      name: "Renamed Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      sharedAt: 100,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })
  })
  test("merge shared project, handles empty display name", () => {
    const projectA: ProjectRow & { displayName?: string } = {
      createdAt: 1000,
      path: "~/to/dir",
      name: "My Project",
      displayName: "",
      id: "54321",
      usedAt: 2000,
      workbenches: [VSCode, Positron],
      lastEditor: VSCode,
      shared: false,
      owner: "gheld",
      ids: new Map([["Extension", "54321"]]),
      type: "project"
    }
    const projectB: ProjectRow = {
      createdAt: 1,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      workbenches: [RStudio],
      lastEditor: RStudio,
      shared: true,
      sharedAt: 100,
      owner: "other",
      ids: new Map([[RStudio, "12345"]]),
      type: "project"
    }

    expect(mergeProjects(projectA, projectB)).toMatchObject({
      createdAt: 1,
      path: "~/to/dir",
      name: "My Project",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, Positron, RStudio],
      lastEditor: VSCode,
      shared: true,
      sharedAt: 100,
      owner: "other",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })
  })
  test("merge shared projects produces same result for different ordered list", () => {
    const projectA: ZodRecentProject = {
      path: "~/to/dir",
      display_name: "",
      id: "12345",
      last_used: 1000,
      name: "project_a",
      canonical_path: "/home/to/dir",
      editors: [RStudio],
      last_editor: RStudio,
      is_shared: false,
      last_used_today: false,
      owner: "Me",
      workbenches: [],
      created: 1
    }
    const projectB: ZodRecentProject = {
      path: "~/to/dir",
      display_name: "Name",
      id: "54321",
      last_used: 2000,
      name: "project_b",
      canonical_path: "/home/to/dir",
      editors: [VSCode],
      last_editor: VSCode,
      is_shared: false,
      last_used_today: false,
      owner: "gheld",
      workbenches: [],
      created: 2
    }

    const model = structuredClone(MOCK_MODEL)
    model.projects = [projectA, projectB]

    let { projects } = mapModelToSessions(model)
    expect(projects.length).toBe(1)
    expect(projects.at(0)).toMatchObject({
      createdAt: 1,
      path: "~/to/dir",
      name: "Name",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, RStudio],
      lastEditor: VSCode,
      owner: "gheld",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })

    model.projects = [projectB, projectA]

    projects = mapModelToSessions(model).projects
    expect(projects.length).toBe(1)
    expect(projects.at(0)).toMatchObject({
      createdAt: 1,
      path: "~/to/dir",
      name: "Name",
      id: "12345",
      usedAt: 2000,
      workbenches: [VSCode, RStudio],
      lastEditor: VSCode,
      owner: "gheld",
      ids: new Map([
        ["Extension", "54321"],
        [RStudio, "12345"]
      ]),
      type: "project"
    })
  })
})
