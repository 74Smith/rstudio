import { describe, expect, test } from "vitest"

import { JupyterLab, Positron, RStudio, VSCode, Workbenches } from "../workbenches"
import type { ZodJob, ZodSession } from "../api/schemas"
import { getDefaultNames, getUsername, isSessionJobActive } from "./model"

describe("getUsername", () => {
  test("returns userDisplayName if it exists", () => {
    const model = { userDisplayName: "John Doe", username: "jdoe" }
    expect(getUsername(model)).toBe("John Doe")
  })

  test("returns username if userDisplayName is undefined", () => {
    const model = { username: "jdoe" }
    expect(getUsername(model)).toBe("jdoe")
  })

  test("returns 'User' if both userDisplayName and username are undefined", () => {
    const model = { userDisplayName: "", username: "" }
    expect(getUsername(model)).toBe("User")
  })

  test("returns 'User' if model is undefined", () => {
    expect(getUsername(undefined)).toBe("User")
  })
})

describe("get default session names", () => {
  test("no sessions in model - generates stock list", () => {
    const model = { sessions: [] }

    const result = getDefaultNames(model)
    Workbenches.forEach((wb) => {
      expect(result.get(wb)).toBe(`${wb}${[RStudio, Positron].includes(wb) ? " Pro" : ""} Session`)
    })
  })

  test("sessions in model with no indexes - generates list with increments (from none to 2)", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "RStudio Pro Session",
          workbench: RStudio
        },
        {
          display_name: "Positron Pro Session",
          workbench: Positron
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 2")
    expect(result.get(Positron)).toBe("Positron Pro Session 2")

    // stock list items (sessions not in model)
    expect(result.get(JupyterLab)).toBe("JupyterLab Session")
    expect(result.get(VSCode)).toBe("VS Code Session")
  })

  test("sessions in model with indexes - generates list with increments", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "RStudio Pro Session 30",
          workbench: RStudio
        },
        {
          display_name: "Positron Pro Session 100",
          workbench: Positron
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 31")
    expect(result.get(Positron)).toBe("Positron Pro Session 101")
    expect(result.get(JupyterLab)).toBe("JupyterLab Session")
    expect(result.get(VSCode)).toBe("VS Code Session")
  })

  test("sessions in model with invalid indexes", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "RStudio Pro Session 3a0", // alpha inside number
          workbench: RStudio
        },
        {
          display_name: "Positron Pro Session 100b", // alpha appended
          workbench: Positron
        },
        {
          display_name: "VS Code Session 10 100b", // valid number not at end
          workbench: VSCode
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 2")
    expect(result.get(Positron)).toBe("Positron Pro Session 2")
    expect(result.get(JupyterLab)).toBe("JupyterLab Session")
    expect(result.get(VSCode)).toBe("VS Code Session 2")
  })

  test("multiple sessions with same workbench in model finds highest valid index", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "RStudio Pro Session 30",
          workbench: RStudio
        },
        {
          display_name: "RStudio Pro Session 100",
          workbench: RStudio
        },
        {
          display_name: "RStudio Pro Session 119b",
          workbench: RStudio
        },
        {
          display_name: "RStudio Pro Session 1",
          workbench: RStudio
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 101")
  })

  test("don't even think about trying to use negative numbers", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "RStudio Pro Session -30",
          workbench: RStudio
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 2")
  })

  test("index must not be zero (that would mean user changed it from default of 1)", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "RStudio Pro Session 0",
          workbench: RStudio
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 2")
  })

  test("index must begin with non-zero", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "RStudio Pro Session 03",
          workbench: RStudio
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 2")
  })

  test("prepended characters are exluded[sic] from matcher even with valid index", () => {
    const model: { sessions: Pick<ZodSession, "display_name" | "workbench">[] } = {
      sessions: [
        {
          display_name: "asdf RStudio Pro Session 10",
          workbench: RStudio
        }
      ]
    }

    const result = getDefaultNames(model)
    expect(result.get(RStudio)).toBe("RStudio Pro Session 2")
  })
})

describe("is session job active", () => {
  const createJob = (options: Partial<ZodJob>): ZodJob => ({
    status: "Canceled",
    id: "",
    cluster: "",
    name: "",
    queues: [],
    args: [],
    command: "",
    exe: "",
    host: "",
    lastUpdateTime: 0,
    stdin: "",
    submissionTime: 0,
    tags: [],
    user: "",
    workingDirectory: "",
    resourceLimits: [],
    placementConstraints: [],
    ...options
  })

  test("session has no jobs in model", () => {
    const model: { jobs: ZodJob[] } = {
      jobs: []
    }

    expect(isSessionJobActive(model, "12345")).toBe(false)
  })

  test("session has no matching jobs in model, model has jobs", () => {
    const model: { jobs: ZodJob[] } = {
      jobs: [
        createJob({
          tags: ["54321"]
        })
      ]
    }

    expect(isSessionJobActive(model, "12345")).toBe(false)
  })

  test("session has matching jobs in model, jobs are not active", () => {
    const model: { jobs: ZodJob[] } = {
      jobs: [
        createJob({
          status: "Failed",
          tags: ["12345"]
        }),
        createJob({
          status: "Canceled",
          tags: ["12345"]
        })
      ]
    }

    expect(isSessionJobActive(model, "12345")).toBe(false)
  })

  test("session has matching jobs in model, job is Pending", () => {
    const model: { jobs: ZodJob[] } = {
      jobs: [
        createJob({
          status: "Pending",
          tags: ["12345"]
        }),
        createJob({
          status: "Canceled",
          tags: ["12345"]
        })
      ]
    }

    expect(isSessionJobActive(model, "12345")).toBe(true)
  })

  test("session has matching jobs in model, job is Running", () => {
    const model: { jobs: ZodJob[] } = {
      jobs: [
        createJob({
          status: "Running",
          tags: ["12345"]
        }),
        createJob({
          status: "Canceled",
          tags: ["12345"]
        })
      ]
    }

    expect(isSessionJobActive(model, "12345")).toBe(true)
  })
})
