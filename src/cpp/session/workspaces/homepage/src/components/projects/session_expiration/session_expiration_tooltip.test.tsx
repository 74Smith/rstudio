import { render } from "@testing-library/react"
import { describe, it } from "vitest"
import { SessionExpirationTooltip } from "./session_expiration_tooltip"
import { createExpirationStore } from "@/lib/api/expiration_store"
import { ExpirationMonitorContext } from "@/lib/api/expiration_provider"

describe("SessionExpirationTooltip Component", () => {
  it("smoke test", () => {
    const store = createExpirationStore()
    render(
      <ExpirationMonitorContext.Provider value={store}>
        <SessionExpirationTooltip sessionId="test-session-id" />)
      </ExpirationMonitorContext.Provider>
    )
  })
})
