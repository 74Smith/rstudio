import { describe, expect, test } from "vitest"
import { z, ZodError, ZodIssueCode } from "zod"
import { timestampOrIso8601ToNumber } from "./zod"
import { safeArray } from "./api/schemas"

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

describe("safeArray", () => {
  test("it can parse valid inputs", () => {
    const schema = z.string()
    const array = ["valid", "another valid", "also valid"]

    // Zod would succeed on all items
    const zodParsed = z.array(schema).safeParse(array)
    expect(zodParsed.success).toBe(true)
    expect(zodParsed.data).toEqual(["valid", "another valid", "also valid"])

    // `safeArray` should also succeed
    const parsed = safeArray(schema).safeParse(array)
    expect(parsed.success).toBe(true)
    expect(parsed.data).toEqual(["valid", "another valid", "also valid"])
  })

  test("it filters invalid items in arrays", () => {
    const schema = z.string()
    const array = ["valid", 123, "another valid"]

    // Zod would fail on the second item
    expect(z.array(schema).safeParse(array).success).toBe(false)

    // `safeArray` should succeed and filter out the invalid item
    const parsed = safeArray(schema).safeParse(array)
    expect(parsed.success).toBe(true)
    expect(parsed.data).toEqual(["valid", "another valid"])
  })
})
