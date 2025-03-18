import { describe, expect, test } from "vitest"
import { ValidationError } from "./types"
import { sortErrors } from "./errors"
describe("error sorting", () => {
  test("empty array", () => {
    const errors: ValidationError[] = []
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([])
  })

  test("singular value array", () => {
    const errors: ValidationError[] = [
      {
        level: "error",
        message: "this is an error"
      }
    ]
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([errors[0]])
  })

  test("already in order array", () => {
    const errors: ValidationError[] = [
      {
        level: "error",
        message: "this is an error"
      },
      {
        level: "warning",
        message: "this is a warning"
      },
      {
        level: "info",
        message: "this is an info"
      }
    ]
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([errors[0], errors[1], errors[2]])
  })

  test("unsorted array", () => {
    const errors: ValidationError[] = [
      {
        level: "warning",
        message: "this is a warning"
      },
      {
        level: "error",
        message: "this is an error"
      },
      {
        level: "info",
        message: "this is an info"
      },
      {
        level: "error",
        message: "this is an second error"
      }
    ]
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([errors[1], errors[3], errors[0], errors[2]])
  })
})
