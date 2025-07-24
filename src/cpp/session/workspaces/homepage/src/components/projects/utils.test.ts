import { describe, expect, test } from "vitest"
import { mapModelToSessions, mergeProjects } from "./utils"
import { zodSchemaModel, type ZodRecentProject } from "@/lib/api/schemas"
import { Positron, RStudio, VSCode } from "@/lib/workbenches"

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
})

test("merge projects", () => {
  const projectA: ZodRecentProject = {
    created: 0,
    path: "~/to/dir",
    display_name: "My Project",
    id: "12345",
    last_used: 1000,
    name: "",
    canonical_path: "/path/to/dir",
    editors: [RStudio],
    last_editor: RStudio,
    is_shared: false,
    last_used_today: false,
    owner: "Me",
    workbenches: []
  }
  const projectB: ZodRecentProject = {
    created: 1000,
    path: "~/to/dir",
    display_name: "My Project",
    id: "54321",
    last_used: 2000,
    name: "",
    canonical_path: "/path/to/dir",
    editors: [VSCode, Positron],
    last_editor: VSCode,
    is_shared: false,
    last_used_today: false,
    owner: "gheld",
    workbenches: []
  }

  expect(mergeProjects({ ...projectA, ids: new Map([[RStudio, "12345"]]) }, projectB)).toMatchObject({
    created: 0,
    path: "~/to/dir",
    display_name: "My Project",
    id: "12345",
    last_used: 2000,
    name: "",
    canonical_path: "/path/to/dir",
    editors: [RStudio, VSCode, Positron],
    last_editor: VSCode,
    is_shared: false,
    last_used_today: false,
    owner: "gheld",
    workbenches: []
  })
})
