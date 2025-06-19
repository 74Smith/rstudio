import { describe, expect, test } from "vitest"
import { isJobTerminal } from "./jobs"
import type { ZodJobStatus } from "../api/schemas"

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
