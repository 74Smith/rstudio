import { ONE_DAY_MS, ONE_HOUR_MS, ONE_MINUTE_MS } from "./constants"
import { formatRelativeDate } from "./date_fns"
import { describe, expect, test } from "vitest"

function range(size: number, startAt = 0) {
  return [...Array(size).keys()].map((i) => i + startAt)
}

describe("formatRelativeDate", () => {
  test("just now if in the last minute", () => {
    const now = new Date().getTime()

    const result = formatRelativeDate(now)
    expect(result).toEqual("just now")
    expect(formatRelativeDate(now - ONE_MINUTE_MS + 1)).toEqual("just now")
    expect(formatRelativeDate(now - ONE_MINUTE_MS)).toEqual("1 minute ago")
  })

  test.each(range(59, 1))("%d minutes ago", (i) => {
    const now = new Date().getTime()
    expect(formatRelativeDate(now - ONE_MINUTE_MS * i)).toEqual(`${i.toString()} minute${i > 1 ? "s" : ""} ago`)
  })

  test.each(range(23, 1))("%d hours ago", (i) => {
    const now = new Date().getTime()
    expect(formatRelativeDate(now - ONE_HOUR_MS * i)).toEqual(`${i.toString()} hour${i > 1 ? "s" : ""} ago`)
  })

  test.each(range(6, 1))("%d days ago", (i) => {
    const now = new Date().getTime()
    expect(formatRelativeDate(now - ONE_DAY_MS * i)).toEqual(`${i.toString()} day${i > 1 ? "s" : ""} ago`)
  })
})
