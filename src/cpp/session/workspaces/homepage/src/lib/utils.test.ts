import { sortingFns, type Row } from "@tanstack/react-table"
import { describe, expect, test, vitest } from "vitest"
import { cn, decodeStreamLines, formatSize, groupedSort, sortValue } from "./utils"
import type { ProjectTableRow } from "@/components/projects/projects_table"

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

  test("format size with fixed precision 1", () => {
    expect(formatSize(1290 * 1024, 1)).toBe("1.3 MB")
  })
  test("format size with fixed precision 2", () => {
    expect(formatSize(2040 * 1024, 2)).toBe("1.99 MB")
  })
  test("format size with fixed precision 3", () => {
    expect(formatSize(8542 * 1024, 3)).toBe("8.342 MB")
  })
  test("format size with fixed precision 3 exact", () => {
    expect(formatSize(8192 * 1024, 3)).toBe("8.000 MB")
  })
})

describe("decodeStreamLines", () => {
  const createMockReader = (chunks: string[]) => {
    let index = 0
    return {
      read: vitest.fn().mockImplementation(() => {
        if (index < chunks.length) {
          const value = new TextEncoder().encode(chunks[index])
          index++
          return Promise.resolve({ value, done: false })
        }
        return Promise.resolve({ value: undefined, done: true })
      }),
      releaseLock: vitest.fn()
    } as unknown as ReadableStreamDefaultReader<Uint8Array>
  }

  test("should yield lines from a single chunk", async () => {
    const reader = createMockReader(["line1\nline2\nline3\n"])
    const lines: string[] = []

    for await (const line of decodeStreamLines(reader)) {
      lines.push(line)
    }

    expect(lines).toEqual(["line1", "line2", "line3"])
  })

  test("should handle lines split across multiple chunks", async () => {
    const reader = createMockReader(["line1\nli", "ne2\nline3\n"])
    const lines: string[] = []

    for await (const line of decodeStreamLines(reader)) {
      lines.push(line)
    }

    expect(lines).toEqual(["line1", "line2", "line3"])
  })

  test("should handle an incomplete line at the end", async () => {
    const reader = createMockReader(["line1\nline2\nline3"])
    const lines: string[] = []

    for await (const line of decodeStreamLines(reader)) {
      lines.push(line)
    }

    expect(lines).toEqual(["line1", "line2", "line3"])
  })

  test("should handle empty chunks", async () => {
    const reader = createMockReader(["line1\n", "", "line2\nline3\n"])
    const lines: string[] = []

    for await (const line of decodeStreamLines(reader)) {
      lines.push(line)
    }

    expect(lines).toEqual(["line1", "line2", "line3"])
  })

  test("should handle an empty stream", async () => {
    const reader = createMockReader([])
    const lines: string[] = []

    for await (const line of decodeStreamLines(reader)) {
      lines.push(line)
    }

    expect(lines).toEqual([])
  })

  test("should trim whitespace from lines", async () => {
    const reader = createMockReader([" line1 \n", " line2\nline3 \n"])
    const lines: string[] = []

    for await (const line of decodeStreamLines(reader)) {
      lines.push(line)
    }

    expect(lines).toEqual(["line1", "line2", "line3"])
  })
})

describe("groupedSort", () => {
  test.each([
    [{ subRows: [], getValue: () => 0 }, { subRows: [], getValue: () => 0 }, 0],
    [{ subRows: [], getValue: () => 100 }, { subRows: [], getValue: () => 200 }, 1],
    [{ subRows: [], getValue: () => 200 }, { subRows: [], getValue: () => -100 }, -1],
    [{ subRows: [], getValue: () => 0 }, { subRows: [], getValue: () => 0 }, 0],
    [{ subRows: [], getValue: () => 100 }, { subRows: [], getValue: () => 200 }, 1],
    [{ subRows: [], getValue: () => 200 }, { subRows: [], getValue: () => -100 }, -1],
    [{ subRows: [{ getValue: () => 100 }], getValue: () => 200 }, { subRows: [], getValue: () => 100 }, 0],
    [{ subRows: [{ getValue: () => 200 }], getValue: () => 200 }, { subRows: [], getValue: () => 100 }, -1],
    [{ subRows: [{ getValue: () => 0 }], getValue: () => 200 }, { subRows: [], getValue: () => 100 }, 1]
  ])("works", (rowA, rowB, expected) => {
    expect(
      groupedSort(rowA as unknown as Row<ProjectTableRow>, rowB as unknown as Row<ProjectTableRow>, "usedAt")
    ).toEqual(expected)
  })
})

describe("groupedSortValue", () => {
  // It picks the ideal value
  test.each([
    [{ subRows: [], getValue: () => 0 }, 0],
    [{ subRows: [], getValue: () => 100 }, 100],
    [{ subRows: [], getValue: () => 200 }, 200],
    [{ subRows: [], getValue: () => 0 }, 0],
    [{ subRows: [], getValue: () => 100 }, 100],
    [{ subRows: [], getValue: () => 200 }, 200],
    [{ subRows: [{ getValue: () => 100 }], getValue: () => 200 }, 100],
    [{ subRows: [{ getValue: () => 200 }], getValue: () => 200 }, 200],
    [{ subRows: [{ getValue: () => 0 }], getValue: () => 200 }, 0],
    [
      { subRows: [{ getValue: () => 100 }, { getValue: () => 200 }, { getValue: () => 300 }], getValue: () => 200 },
      100
    ],
    [{ subRows: [{ getValue: () => 100 }, { getValue: () => 200 }, { getValue: () => 300 }], getValue: () => 200 }, 100]
  ])("works", (rowA, expected) => {
    expect(
      sortValue(rowA as unknown as Row<ProjectTableRow>, "usedAt", sortingFns.datetime).getValue("usedAt")
    ).toEqual(expected)
  })
})
