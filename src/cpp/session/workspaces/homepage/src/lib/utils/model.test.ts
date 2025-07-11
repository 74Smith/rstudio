import { describe, expect, it } from "vitest"

import { getUsername } from "./model"

describe("getUsername", () => {
  it("returns userDisplayName if it exists", () => {
    const model = { userDisplayName: "John Doe", username: "jdoe" }
    expect(getUsername(model)).toBe("John Doe")
  })

  it("returns username if userDisplayName is undefined", () => {
    const model = { username: "jdoe" }
    expect(getUsername(model)).toBe("jdoe")
  })

  it("returns 'User' if both userDisplayName and username are undefined", () => {
    const model = { userDisplayName: "", username: "" }
    expect(getUsername(model)).toBe("User")
  })

  it("returns 'User' if model is undefined", () => {
    expect(getUsername(undefined)).toBe("User")
  })
})
