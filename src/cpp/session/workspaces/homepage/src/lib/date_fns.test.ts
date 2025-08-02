import { describe, expect, test } from "vitest"
import { ONE_DAY_MS, ONE_HOUR_MS, ONE_MINUTE_MS } from "./constants"
import { formatDuration, formatExpiration, formatRelativeDate } from "./date_fns"

function range(size: number, startAt = 0) {
  return [...Array(size).keys()].map((i) => i + startAt)
}

describe("formatRelativeDate", () => {
  test("just now if in the last minute", () => {
    const now = new Date().getTime()

    const result = formatRelativeDate(now, now)
    expect(result).toEqual("just now")
    expect(formatRelativeDate(now - ONE_MINUTE_MS + 2, now)).toEqual("just now")
    expect(formatRelativeDate(now - ONE_MINUTE_MS, now)).toEqual("1 minute ago")
  })

  test.each(range(59, 1))("%d minutes ago", (i) => {
    const now = new Date().getTime()
    expect(formatRelativeDate(now - ONE_MINUTE_MS * i, now)).toEqual(`${i.toString()} minute${i > 1 ? "s" : ""} ago`)
  })

  test.each(range(23, 1))("%d hours ago", (i) => {
    const now = new Date().getTime()
    expect(formatRelativeDate(now - ONE_HOUR_MS * i, now)).toEqual(`${i.toString()} hour${i > 1 ? "s" : ""} ago`)
  })

  test.each(range(6, 1))("%d days ago", (i) => {
    const now = new Date().getTime()
    expect(formatRelativeDate(now - ONE_DAY_MS * i, now)).toEqual(`${i.toString()} day${i > 1 ? "s" : ""} ago`)
  })
})

describe("formatDuration", () => {
  test("formats 0 milliseconds as 00:00:00", () => {
    expect(formatDuration(0)).toBe("00:00:00")
  })

  test("formats less than a minute correctly", () => {
    expect(formatDuration(5_000)).toBe("00:00:05") // 5 seconds
    expect(formatDuration(59_000)).toBe("00:00:59") // 59 seconds
  })

  test("formats exactly one minute correctly", () => {
    expect(formatDuration(60_000)).toBe("00:01:00") // 1 minute
  })

  test("formats minutes and seconds correctly", () => {
    expect(formatDuration(125_000)).toBe("00:02:05") // 2 minutes and 5 seconds
  })

  test("formats exactly one hour correctly", () => {
    expect(formatDuration(3600_000)).toBe("01:00:00") // 1 hour
  })

  test("formats hours, minutes, and seconds correctly", () => {
    expect(formatDuration(3661_000)).toBe("01:01:01") // 1 hour, 1 minute, and 1 second
    expect(formatDuration(7322_000)).toBe("02:02:02") // 2 hours, 2 minutes, and 2 seconds
  })

  test("formats durations longer than a day correctly", () => {
    expect(formatDuration(90061000)).toBe("25:01:01") // 25 hours, 1 minute, and 1 second
  })

  describe("with negative durations", () => {
    test("formats -1 millisecond as 00:00:00", () => {
      expect(formatDuration(-1)).toBe("00:00:00")
    })

    test("formats negative durations less than a minute as 00:00:00", () => {
      expect(formatDuration(-5000)).toBe("00:00:00") // -5 seconds
      expect(formatDuration(-59000)).toBe("00:00:00") // -59 seconds
    })

    test("formats negative durations longer than a minute as 00:00:00", () => {
      expect(formatDuration(-60000)).toBe("00:00:00") // -1 minute
      expect(formatDuration(-3661000)).toBe("00:00:00") // -1 hour, 1 minute, and 1 second
    })
  })
})

describe("formatExpiration", () => {
  test('formats 0 milliseconds as "now"', () => {
    expect(formatExpiration(0)).toBe("now")
  })

  test("formats less than a minute correctly", () => {
    expect(formatExpiration(5_000)).toBe("5s") // 5 seconds
    expect(formatExpiration(59_000)).toBe("59s") // 59 seconds
  })

  test("formats exactly one minute correctly", () => {
    expect(formatExpiration(60_000)).toBe("1m") // 1 minute
  })

  test("formats minutes and seconds correctly", () => {
    expect(formatExpiration(125_000)).toBe("2m") // 2 minutes and 5 seconds
  })

  test("formats exactly one hour correctly", () => {
    expect(formatExpiration(3600_000)).toBe("1h") // 1 hour
  })

  test("formats hours, minutes, and seconds correctly", () => {
    expect(formatExpiration(3661_000)).toBe("1h") // 1 hour, 1 minute, and 1 second
    expect(formatExpiration(7322_000)).toBe("2h") // 2 hours, 2 minutes, and 2 seconds
  })

  test("formats durations longer than a day correctly", () => {
    expect(formatExpiration(90061000)).toBe("1d") // 25 hours, 1 minute, and 1 second
  })

  describe("with negative durations", () => {
    test('formats -1 millisecond as "now" (minimum allowed 0)', () => {
      expect(formatExpiration(-1)).toBe("now")
    })

    test('formats negative durations less than a minute as "now" (minimum allowed 0)', () => {
      expect(formatExpiration(-5000)).toBe("now") // -5 seconds
      expect(formatExpiration(-59000)).toBe("now") // -59 seconds
    })

    test('formats negative durations longer than a minute as "now" (minimum allowed 0)', () => {
      expect(formatExpiration(-60000)).toBe("now") // -1 minute
      expect(formatExpiration(-3661000)).toBe("now") // -1 hour, 1 minute, and 1 second
    })
  })
})
