import { expect, test } from "vitest"
import { cn, flattenValues } from "./utils"

test("cn() takes an array of strings", () => {
  expect(cn(["foo", "bar"])).toBe("foo bar")
})

test("cn() takes a simple string", () => {
  expect(cn("foo bar")).toBe("foo bar")
})

test("cn() takes a simple string with extra whitespace", () => {
  expect(cn("foo       bar")).toBe("foo bar")
})

test("flattenValues", () => {
  const config = {
    top: {
      foo: { version: "1234", value: "bar" },
      baz: {
        ping: { version: "5678", value: "pong" }
      }
    }
  }

  expect(flattenValues(config)).toEqual(
    new Map(
      Object.entries({
        "top.foo": { version: "1234", value: "bar" },
        "top.baz.ping": { version: "5678", value: "pong" }
      })
    )
  )
})
