import { describe, expect, it } from "vitest"
import { pluralize } from "./pluralize"

describe("pluralize", () => {
  it("returns the singular form when count is 1", () => {
    expect(pluralize(1, "apple")).toBe("apple")
  })

  it("returns the plural form when count is greater than 1 and plural is provided", () => {
    expect(pluralize(2, "person", "people")).toBe("people")
  })

  it("returns the singular form with 's' appended when count is greater than 1 and plural is not provided", () => {
    expect(pluralize(3, "apple")).toBe("apples")
  })

  it("returns the plural form when count is 0 and plural is provided", () => {
    expect(pluralize(0, "person", "people")).toBe("people")
  })

  it("returns the singular form with 's' appended when count is 0 and plural is not provided", () => {
    expect(pluralize(0, "apple")).toBe("apples")
  })

  it("handles negative counts correctly", () => {
    expect(pluralize(-1, "apple")).toBe("apples")
    expect(pluralize(-1, "person", "people")).toBe("people")
  })
})
