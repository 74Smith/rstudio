import { describe, expect, test } from "vitest"
import { Positron, VSCode } from "../workbenches"
import type { SessionExpirationData } from "./types"
import { createExpirationStore, getWorkbenchTimeoutMs, sessionExpirationsNeedUpdate } from "./expiration_store"
import { zodSchemaModel } from "./schemas"
import { MOCK_MODEL } from "@/test/handlers"

const createModel = () => {
  const model = structuredClone(MOCK_MODEL)
  model.sessions = model.sessions.slice(0, 1)
  model.sessions[0].id = "12345"
  model.sessions[0].workbench = VSCode

  model.workbench_session_timeout_kill_hours = {
    [VSCode]: 0.5,
    [Positron]: 2
  }

  return model
}

const HOURS_TO_MS = 1000 * 60 * 60

describe("get workbench timeout hours", () => {
  test("no model", () => {
    // empty map
    const timeoutHours = getWorkbenchTimeoutMs()
    expect(timeoutHours).toBeInstanceOf(Map)
    expect(timeoutHours.size).toBe(0)
  })

  test("with model, model does not have workbench timeout kill", () => {
    const model = zodSchemaModel.parse(createModel())
    model.workbench_session_timeout_kill_hours = {}
    // empty map
    const timeoutHours = getWorkbenchTimeoutMs(zodSchemaModel.parse(model))
    expect(timeoutHours).toBeInstanceOf(Map)
    expect(timeoutHours.size).toBe(0)
  })

  test("with model, model has has workbench timeout kill", () => {
    const model = zodSchemaModel.parse(createModel())
    // empty map
    const timeoutHours = getWorkbenchTimeoutMs(zodSchemaModel.parse(model))
    expect(timeoutHours).toBeInstanceOf(Map)
    expect(timeoutHours.size).toBe(2)
    expect(timeoutHours.get(VSCode)).toBe(0.5 * HOURS_TO_MS)
    expect(timeoutHours.get(Positron)).toBe(2 * HOURS_TO_MS)
  })
})

describe("check for expirations in model, using cached expirations", () => {
  describe("model is not configured for expirations", () => {
    test("no cached expirations, check should be empty", () => {
      const model = zodSchemaModel.parse(createModel())
      model.workbench_session_timeout_kill_hours = {}

      const expirations = new Map<string, SessionExpirationData>()

      expect(sessionExpirationsNeedUpdate(expirations, model)).toEqual([])
    })

    test("existing cached expirations, check should be empty", () => {
      const model = zodSchemaModel.parse(createModel())
      model.workbench_session_timeout_kill_hours = {}

      const expirations = new Map<string, SessionExpirationData>([
        [
          "12345",
          {
            sessionId: "12345",
            workbench: VSCode,
            timeout: 144000,
            expirationTime: Date.now() + 1000 * 60 * 16 // 16 minutes in the future
          }
        ]
      ])

      expect(sessionExpirationsNeedUpdate(expirations, model)).toEqual([])
    })
  })

  describe("model is configured for expirations", () => {
    test("model has no eligible sessions, check should be empty", () => {
      const model = zodSchemaModel.parse(createModel())
      model.workbench_session_timeout_kill_hours = { [VSCode]: 0.26 } // 16.6 minutes

      model.sessions[0].created = Date.now() // created is less than 15 minutes from now
      model.sessions[0].workbench = VSCode
      const expirations = new Map<string, SessionExpirationData>()

      expect(sessionExpirationsNeedUpdate(expirations, model)).toEqual([])
    })

    test("model has eligible session, check should find session", () => {
      const model = zodSchemaModel.parse(createModel())
      model.workbench_session_timeout_kill_hours = { [VSCode]: 0.26 } // 16.6 minutes

      model.sessions[0].created = Date.now() - 1000 * 60 * 15 // created is less than 16 minutes from now
      model.sessions[0].workbench = VSCode
      const expirations = new Map<string, SessionExpirationData>()

      expect(sessionExpirationsNeedUpdate(expirations, model)).toEqual([model.sessions[0].id])
    })
  })
})

describe("expiration update behavior", () => {
  test("no timeout kill data in model returns early", async () => {
    const model = zodSchemaModel.parse(createModel())
    delete model.workbench_session_timeout_kill_hours

    const store = createExpirationStore()

    store.getState().updateExpirations([{ sessionId: "12345", lastSeen: Date.now(), username: "gheld" }], model)

    expect(store.getState().expirations.size).toBe(0)
  })

  test("no keys in timeout kill data in model returns early", async () => {
    const model = zodSchemaModel.parse(createModel())
    model.workbench_session_timeout_kill_hours = {}

    const store = createExpirationStore()

    store.getState().updateExpirations([{ sessionId: "12345", lastSeen: Date.now(), username: "gheld" }], model)

    expect(store.getState().expirations.size).toBe(0)
  })

  describe("start with no expirations", () => {
    test("no sessions in model returns empty map", async () => {
      const model = zodSchemaModel.parse(createModel())
      model.sessions = []

      const store = createExpirationStore()

      store.getState().updateExpirations([{ sessionId: "12345", lastSeen: Date.now(), username: "gheld" }], model)

      expect(store.getState().expirations.size).toBe(0)
    })

    test("session not in model returns empty map", async () => {
      const model = zodSchemaModel.parse(createModel())

      const store = createExpirationStore()

      store.getState().updateExpirations([{ sessionId: "54321", lastSeen: Date.now(), username: "gheld" }], model)

      expect(store.getState().expirations.size).toBe(0)
    })
  })

  describe("start with expirations", () => {
    test("no sessions in model is a no-op", async () => {
      const model = zodSchemaModel.parse(createModel())
      model.sessions = []

      const store = createExpirationStore()
      store.getState().expirations = new Map([
        [
          "12345",
          {
            sessionId: "12345",
            workbench: VSCode,
            timeout: 144000,
            expirationTime: Date.now()
          }
        ]
      ])

      store.getState().updateExpirations([{ sessionId: "12345", lastSeen: Date.now(), username: "gheld" }], model)

      expect(store.getState().expirations.size).toBe(0)
    })

    test("session in model clears existing expiration if there is no lastSeen data", async () => {
      const model = zodSchemaModel.parse(createModel())

      const store = createExpirationStore()
      store.getState().expirations = new Map([
        [
          "12345",
          {
            sessionId: "12345",
            workbench: VSCode,
            lastSeen: Date.now() - 1000 * 60 * 5,
            timeout: 1000 * 60 * 5
          }
        ]
      ])

      store.getState().updateExpirations([], model)

      expect(store.getState().expirations.size).toBe(0)
    })

    test("session in model updates existing expiration if there is lastSeen data", async () => {
      const model = zodSchemaModel.parse(createModel())

      const now = Date.now()

      const store = createExpirationStore()
      store.getState().expirations = new Map([
        [
          "12345",
          {
            sessionId: "12345",
            workbench: VSCode,
            lastSeen: now - 1000 * 60 * 5,
            timeout: 1000 * 60 * 5
          }
        ]
      ])

      store.getState().updateExpirations([{ sessionId: "12345", lastSeen: now, username: "gheld" }], model)

      expect(store.getState().expirations.size).toBe(1)
    })
  })
})
