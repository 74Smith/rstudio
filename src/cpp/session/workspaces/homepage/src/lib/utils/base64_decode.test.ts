import { describe, expect, it } from "vitest"
import { decodeBase64 } from "./base64_decode"

describe("base64decode", () => {
  it("nominal decode", () => {
    expect(decodeBase64("SGVsbG8gV29ybGQhCg==")).toBe("Hello World!\n")
  })

  it("invalid base 64 input", () => {
    expect(decodeBase64("string value!")).toBe("string value!")
  })

  it("really long invalid input truncates", () => {
    expect(decodeBase64(new Array(250).fill("apple!").join(" ")).length).toBe(256 + 3)
  })

  it("really long valid input does not truncate", () => {
    expect(decodeBase64(btoa(new Array(250).fill("apple").join(" "))).length).toBe(6 * 250 - 1)
  })
})
