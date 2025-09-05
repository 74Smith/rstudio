import { describe, it } from "vitest"
import { ExpirationMonitor } from "./expiration_monitor"
import { render } from "@/test/utils"

describe("ExpirationMonitor", () => {
  it("smoke test", () => {
    render(<ExpirationMonitor />)
  })
})
