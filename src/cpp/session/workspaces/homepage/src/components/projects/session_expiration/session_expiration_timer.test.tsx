import { describe, it } from "vitest"
import { SessionExpirationTimer } from "./session_expiration_timer"
import { render } from "@/test/utils"
import { ExpirationMonitorContext } from "@/lib/api/expiration_provider"
import { createExpirationStore } from "@/lib/api/expiration_store"
import type { Workbench } from "@/lib/workbenches"

describe("SessionExpirationTimer Component", () => {
  it("smoektest", () => {
    const store = createExpirationStore()

    // Setup mock data
    const expirations = new Map<
      string,
      { sessionId: string; workbench: Workbench; timeout: number; expirationTime: number }
    >()
    expirations.set("mock-session-id", {
      sessionId: "mock-session-id",
      workbench: "RStudio",
      timeout: 10 * 60 * 1000, // 10 minutes
      expirationTime: Date.now() + 10 * 60 * 1000 // 10 minutes from now
    })
    store.setState({ expirations })

    render(
      <ExpirationMonitorContext.Provider value={store}>
        <SessionExpirationTimer sessionId="mock-session-id" />
      </ExpirationMonitorContext.Provider>
    )
  })

  it("smoke test no session", () => {
    render(<SessionExpirationTimer sessionId={undefined} />)
  })
})
