import { describe, expect, test } from "vitest"
import type { ZodJobStatus } from "../api/schemas"
import type { ZodJob } from "../api/schemas"
import { isJobAudited, isJobTerminal } from "./jobs"

import { abnormalExits } from "./jobs"
import { MOCK_JOBS } from "@/test/mocks"

describe("isJobTerminal", () => {
  test.each(["Canceled", "Failed", "Finished", "Killed", "Suspended"] as ZodJobStatus[])(
    "the status $0 is terminal",
    (value) => {
      expect(isJobTerminal(value)).toBe(true)
    }
  )

  test.each(["Pending", "Running"] as ZodJobStatus[])("the status $0 is not terminal", (value) => {
    expect(isJobTerminal(value)).toBe(false)
  })
})

const now = Date.now()

const job = (props: Partial<ZodJob> = {}): ZodJob => ({
  ...MOCK_JOBS[0],
  status: "Running",
  submissionTime: now - 5_000,
  lastUpdateTime: now,
  ...props
})

describe("abnormalExits", () => {
  test("should return empty array for no jobs", () => {
    const current: ZodJob[] = []
    const result = abnormalExits(current)
    expect(result).toEqual([])
  })

  describe("no abnormal exit", () => {
    test.each([0, 100, 101, 102, 143])("previous job undefined, current job has exit code [%d]", (exitCode) => {
      const current: ZodJob[] = [job({ id: "1", exitCode, status: "Finished" })]
      const result = abnormalExits(current, now - 1)
      expect(result).toEqual([])
    })

    test("current job has no exit code and Finished", () => {
      const current: ZodJob[] = [job({ id: "1", status: "Finished" })]
      const result = abnormalExits(current, now - 1)
      expect(result).toEqual([])
    })

    test("job failed, timestamp is newer than job", () => {
      const current: ZodJob[] = [job({ id: "1", exitCode: 1, status: "Failed" })]
      const result = abnormalExits(current, now + 1)
      expect(result).toEqual([])
    })

    test("multiple jobs with normal exit codes", () => {
      const current: ZodJob[] = [
        job({ id: "1", exitCode: 0, status: "Finished" }),
        job({ id: "2", exitCode: 100, status: "Finished" }),
        job({ id: "3", exitCode: 101, status: "Finished" }),
        job({ id: "4", exitCode: 102, status: "Finished" }),
        job({ id: "5", exitCode: 143, status: "Finished" })
      ]
      const result = abnormalExits(current, now - 1)
      expect(result).toEqual([])
    })
  })

  describe("abnormal exit", () => {
    test("current job has abnormal exit code (but not Failed)", () => {
      const current: ZodJob[] = [job({ id: "1", exitCode: 1, status: "Finished" })]
      const result = abnormalExits(current, now)
      expect(result).toEqual(["1"])
    })

    test("current job failed with no exit code", () => {
      const current: ZodJob[] = [job({ id: "1", status: "Failed" })]
      const result = abnormalExits(current, now)
      expect(result).toEqual(["1"])
    })

    test("multiple jobs with mixed normal and abnormal", () => {
      const current: ZodJob[] = [
        job({ id: "1", exitCode: 1, status: "Finished" }),
        job({ id: "2", exitCode: 0, status: "Finished" }),
        job({ id: "3", exitCode: 2, status: "Failed" }),
        job({ id: "4", exitCode: 3, status: "Killed" }),
        job({ id: "5", exitCode: 4, status: "Canceled" }),
        job({ id: "6", status: "Canceled" }),
        job({ id: "7", status: "Failed" })
      ]
      const result = abnormalExits(current, now)
      expect(result).toEqual(["1", "3", "4", "5", "7"])
    })
  })
})

describe("is job audited", () => {
  test("isJobAudited returns true for audited job (with tag)", () => {
    expect(isJobAudited({ tags: ["pwb-audited-job:true"] })).toBe(true)
  })
  test("isJobAudited returns false if job has no tags", () => {
    expect(isJobAudited({ tags: [] })).toBe(false)
  })
  test("isJobAudited returns false if job has irrelevant tags", () => {
    expect(isJobAudited({ tags: ["other-tag"] })).toBe(false)
  })
})
