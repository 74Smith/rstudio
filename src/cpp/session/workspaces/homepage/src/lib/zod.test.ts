import { describe, expect, test } from "vitest"
import { timestampOrIso8601ToNumber } from "./zod"
import { ZodError, ZodIssueCode } from "zod"

describe("timestampOrIso8601ToNumber", () => {
  test("given a valid ISO8601 date string, it should return the timestamp", () => {
    const dateString = "2023-10-01T12:00:00Z"
    const result = timestampOrIso8601ToNumber.parse(dateString)
    expect(result).toBe(new Date(dateString).getTime())
  })

  test("given a valid timestamp, it should return the same value", () => {
    const timestamp = 1696156800000
    const result = timestampOrIso8601ToNumber.parse(timestamp)
    expect(result).toBe(timestamp)
  })

  test("given an invalid ISO8601 date string, it should throw an error", () => {
    const invalidDateString = "invalid-date-string"
    expect(() => timestampOrIso8601ToNumber.parse(invalidDateString)).toThrow(ZodError)

    const result = timestampOrIso8601ToNumber.safeParse(invalidDateString)
    expect(result.success).toBe(false)
    expect(result.error?.issues).toContainEqual({
      code: ZodIssueCode.custom,
      message: "Not a valid date",
      path: []
    })
  })
})
