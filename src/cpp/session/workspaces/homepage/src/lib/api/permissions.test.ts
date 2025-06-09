import { MOCK_MODEL } from "@/test/handlers"
import { canShutdownSession, canSuspendSession } from "./permissions"
import { describe, expect, test } from "vitest"
import { zodSchemaSession } from "@/components/projects/utils"

describe("Permissions API", () => {
  describe("canSuspendSession", () => {
    test.each([
      {
        session: MOCK_MODEL.sessions[0],
        expected: true
      },
      {
        session: MOCK_MODEL.sessions[1],

        expected: false
      },
      {
        session: MOCK_MODEL.sessions[2],
        expected: false
      },
      {
        session: MOCK_MODEL.sessions[3],
        expected: false
      },
      {
        session: MOCK_MODEL.sessions[4],
        expected: false
      },
      {
        session: MOCK_MODEL.sessions[5],
        expected: false
      }
    ])("Session (activity_state: $session.activity_state, workbench: $session.workbench)", ({ session, expected }) => {
      expect(canSuspendSession(zodSchemaSession.parse(session))).toBe(expected)
    })
  })

  describe("canShutdownSession", () => {
    test.each([
      {
        session: MOCK_MODEL.sessions[0],
        expected: true
      },
      {
        session: MOCK_MODEL.sessions[1],

        expected: true
      },
      {
        session: MOCK_MODEL.sessions[2],
        expected: true
      },
      {
        session: MOCK_MODEL.sessions[3],
        expected: true
      },
      {
        session: MOCK_MODEL.sessions[4],
        expected: true
      },
      {
        session: MOCK_MODEL.sessions[5],
        expected: true
      }
    ])("Session (activity_state: $session.activity_state)", ({ session, expected }) => {
      expect(canShutdownSession(zodSchemaSession.parse(session))).toBe(expected)
    })
  })
})
