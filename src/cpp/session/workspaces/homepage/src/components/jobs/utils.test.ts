import { describe, expect, test } from "vitest"
import { parseArgs } from "./utils"

describe("parse job args", () => {
  test("parseArgs works with empty array", () => {
    const args: string[] = []
    const result = parseArgs(args)
    expect(result).toEqual([])
  })

  test("parseArgs works with singular flag arg", () => {
    const args: string[] = ["--flag"]
    const result = parseArgs(args)
    expect(result).toEqual([{ arg: "--flag" }])
  })

  test("parseArgs works with singular non-flag arg", () => {
    const args: string[] = ["value"]
    const result = parseArgs(args)
    expect(result).toEqual([{ arg: "value" }])
  })

  test("parseArgs works with only flag args", () => {
    const args: string[] = ["--flag1", "--flag2", "--flag3"]
    const result = parseArgs(args)
    expect(result).toEqual([{ arg: "--flag1" }, { arg: "--flag2" }, { arg: "--flag3" }])
  })

  test("parseArgs works with only non-flag args", () => {
    const args: string[] = ["value1", "value2", "value3"]
    const result = parseArgs(args)
    expect(result).toEqual([{ arg: "value1" }, { arg: "value2" }, { arg: "value3" }])
  })

  test("parseArgs happy path - evenly interleved flag-value pairs", () => {
    const args: string[] = ["--flag1", "value1", "--flag2", "value2", "--flag3", "value3"]
    const result = parseArgs(args)
    expect(result).toEqual([
      { arg: "--flag1", value: "value1" },
      { arg: "--flag2", value: "value2" },
      { arg: "--flag3", value: "value3" }
    ])
  })

  test("parseArgs unhappy path - mixed flag-value pairs", () => {
    const args: string[] = ["--flag1", "value1", "value2", "--flag3", "value3"]
    const result = parseArgs(args)
    expect(result).toEqual([
      { arg: "--flag1", value: "value1" },
      { arg: "value2" },
      { arg: "--flag3", value: "value3" }
    ])
  })
})
