import { describe, expect, test } from "vitest"
import { zodSchemaJob, zodSchemaSession, type ZodSession } from "@/lib/api/schemas"
import { cleanupFreshSessions } from "@/lib/utils/sessions"
import { MOCK_MODEL } from "@/test/handlers"
import { MOCK_JOBS } from "@/test/mocks"

const session: ZodSession = zodSchemaSession.parse({
  ...MOCK_MODEL.sessions[0],
  activity_state: "running"
})

describe("cleanup fresh session ids", () => {
  describe("nothing to clean up", () => {
    test("no fresh sessions, no model sessions, no model jobs", () => {
      const result = cleanupFreshSessions([], { sessions: [], jobs: [] })
      expect(result).toEqual([])
    })

    test("no fresh sessions, model has session, no model jobs", () => {
      const result = cleanupFreshSessions([], {
        sessions: [
          {
            ...session
          }
        ],
        jobs: []
      })
      expect(result).toEqual([])
    })

    test("fresh session, model has session with same id, no model jobs", () => {
      const result = cleanupFreshSessions([session.id], {
        sessions: [
          {
            ...session
          }
        ],
        jobs: []
      })
      expect(result).toEqual([])
    })

    test("fresh session, model has session with same id, model job is not terminal", () => {
      const result = cleanupFreshSessions([session.id], {
        sessions: [
          {
            ...session
          }
        ],
        jobs: [
          {
            ...zodSchemaJob.parse(MOCK_JOBS[0]),
            status: "Running",
            tags: [session.id]
          }
        ]
      })
      expect(result).toEqual([])
    })

    test("fresh session, model has session with same id, one terminal job one active job", () => {
      const result = cleanupFreshSessions([session.id], {
        sessions: [
          {
            ...session
          }
        ],
        jobs: [
          {
            ...zodSchemaJob.parse(MOCK_JOBS[0]),
            status: "Running",
            tags: [session.id]
          },
          {
            ...zodSchemaJob.parse(MOCK_JOBS[0]),
            status: "Finished",
            tags: [session.id]
          }
        ]
      })
      expect(result).toEqual([])
    })
  })
  describe("ids to clean up", () => {
    test("fresh session, model does not have session", () => {
      const result = cleanupFreshSessions(["123"], {
        sessions: [
          {
            ...session
          }
        ],
        jobs: []
      })
      expect(result).toEqual(["123"])
    })

    test("fresh sessions, model has session with same id", () => {
      const result = cleanupFreshSessions(["123", session.id], {
        sessions: [
          {
            ...session
          }
        ],
        jobs: []
      })
      expect(result).toEqual(["123"])
    })

    test("fresh session, model has session with same id, model job is terminal", () => {
      const result = cleanupFreshSessions([session.id], {
        sessions: [
          {
            ...session
          }
        ],
        jobs: [
          {
            ...zodSchemaJob.parse(MOCK_JOBS[0]),
            status: "Finished",
            tags: [session.id]
          }
        ]
      })
      expect(result).toEqual([session.id])
    })

    test("session is in a terminal state", () => {
      const result = cleanupFreshSessions([session.id], {
        sessions: [
          {
            ...session,
            activity_state: "finished"
          }
        ],
        jobs: []
      })
      expect(result).toEqual([session.id])
    })
  })
})
