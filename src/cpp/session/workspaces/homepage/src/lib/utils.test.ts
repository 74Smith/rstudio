import { describe, test, expect } from "vitest"
import { cn, formatSize } from "./utils"

describe("cn() behavior", () => {
  test("cn() merges and normalizes class names", () => {
    // Takes an array of strings
    expect(cn(["foo", "bar"])).toBe("foo bar")

    // Takes a simple string
    expect(cn("foo bar")).toBe("foo bar")

    // Normalizes whitespace
    expect(cn("foo       bar")).toBe("foo bar")

    // Test case from the tailwind-merge documentation
    expect(cn("px-2 py-1 bg-red hover:bg-dark-red", "p-3 bg-[#B91C1C]")).toBe("hover:bg-dark-red p-3 bg-[#B91C1C]")
  })
})

describe("format size", () => {
  test("format size exact bytes", () => {
    expect(formatSize(1)).toBe("1 B")
  })
  test("format size floating input rounded bytes", () => {
    expect(formatSize(1.8)).toBe("2 B")
  })
  test("format size kb boundary bytes", () => {
    expect(formatSize(1023)).toBe("1023 B")
  })

  test("format size exact kilobytes", () => {
    expect(formatSize(1024)).toBe("1 KB")
  })
  test("format size inexact kilobytes rounded down", () => {
    expect(formatSize(1028)).toBe("1 KB")
  })
  test("format size inexact kilobytes rounded up", () => {
    expect(formatSize(2040)).toBe("2 KB")
  })
  test("format size mb bouindary kb", () => {
    expect(formatSize(1024 * 1023)).toBe("1023 KB")
  })

  test("format size exact megabytes", () => {
    expect(formatSize(1024 * 1024)).toBe("1 MB")
  })
  test("format size inexact megabytes rounded down", () => {
    expect(formatSize(1028 * 1024)).toBe("1 MB")
  })
  test("format size inexact megabytes rounded up", () => {
    expect(formatSize(2040 * 1024)).toBe("2 MB")
  })

  test("format size beyond petabytes", () => {
    expect(formatSize(Math.pow(1024, 7))).toBe("1024 PB")
  })
  test("format size far beyond petabytes", () => {
    expect(formatSize(Math.pow(1024, 8))).toBe("1048576 PB")
  })
})
