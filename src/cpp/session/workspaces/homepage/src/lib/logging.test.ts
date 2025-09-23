import { test, vi, describe, expect } from "vitest"
import { log, logLevels, type LogLevel } from "./logging"

describe("logging tests", () => {
  test.each<[LogLevel, keyof typeof log & LogLevel, boolean]>([
    //[ level, functionkey, called ]
    ["debug", "debug", true],
    ["debug", "info", true],
    ["debug", "log", true],
    ["debug", "warn", true],
    ["debug", "error", true],

    ["info", "debug", false],
    ["info", "info", true],
    ["info", "log", true],
    ["info", "warn", true],
    ["info", "error", true],

    ["log", "debug", false],
    ["log", "info", false],
    ["log", "log", true],
    ["log", "warn", true],
    ["log", "error", true],

    ["warn", "debug", false],
    ["warn", "info", false],
    ["warn", "log", false],
    ["warn", "warn", true],
    ["warn", "error", true],

    ["error", "debug", false],
    ["error", "info", false],
    ["error", "log", false],
    ["error", "warn", false],
    ["error", "error", true],

    ["off", "debug", false],
    ["off", "info", false],
    ["off", "log", false],
    ["off", "warn", false],
    ["off", "error", false]
  ])("%s level, calling %s function", (level, fnKey, result) => {
    const mockFn = vi.fn()
    console.log = mockFn
    console.warn = mockFn
    console.error = mockFn
    log.level = level

    log[fnKey](level, fnKey, result)
    if (result) {
      expect(mockFn).toHaveBeenCalled()
    } else {
      expect(mockFn).not.toHaveBeenCalled()
    }
  })

  test.each(logLevels)("set level works when level is valid: %s", (level) => {
    log.level = level
  })

  test.each(logLevels)("store function is called when valid level is changed: %s", (level) => {
    const mockFn = vi.fn()
    log.store = mockFn
    log.level = level

    expect(mockFn).toHaveBeenCalledWith(level)
  })

  test.each([undefined, null, "", "not valid", 1, false, () => undefined, { test: "value" }])(
    "set level throws when level is invalid, doesn't change level: %s",
    (level) => {
      log.level = "log"
      expect(log.level).toBe("log")
      // do a heinous force-cast to get around typescript
      expect(() => (log.level = level as unknown as string)).toThrowError(TypeError)
      expect(log.level).toBe("log")
    }
  )
})
