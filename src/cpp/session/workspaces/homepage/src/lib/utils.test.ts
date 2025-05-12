import { test, expect } from "vitest"
import { cn } from "./utils"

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
