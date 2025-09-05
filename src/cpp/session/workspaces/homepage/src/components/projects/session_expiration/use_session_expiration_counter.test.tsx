import { afterEach, beforeEach, describe, expect, it, test, vi } from "vitest"
import { renderHook } from "@testing-library/react"
import { useSessionExpirationCounter } from "./use_session_expiration_counter"
import { act } from "@/test/utils"
import { createExpirationStore } from "@/lib/api/expiration_store"
import { ExpirationMonitorContext } from "@/lib/api/expiration_provider"

describe("useSessionExpirationCounter hook", () => {
  beforeEach(() => vi.useFakeTimers())
  afterEach(() => vi.resetAllMocks())

  it("smoke test", () => {
    const store = createExpirationStore()
    renderHook(() => useSessionExpirationCounter("test-session-id"), {
      wrapper: ({ children }) => (
        <ExpirationMonitorContext.Provider value={store}>{children}</ExpirationMonitorContext.Provider>
      )
    })
  })

  it("if the session is not found, it is stuck at 15 minutes", () => {
    const store = createExpirationStore()
    const result = renderHook(() => useSessionExpirationCounter("test-session-id"), {
      wrapper: ({ children }) => (
        <ExpirationMonitorContext.Provider value={store}>{children}</ExpirationMonitorContext.Provider>
      )
    })

    // Remaining time should default to 15 minutes (900,000 ms)
    expect(result.result.current).toEqual(900000)

    act(() => vi.advanceTimersByTime(1_000))

    // Remaining time will stay the same. This can likely be improved, though I suspect this case is not possible.
    expect(result.result.current).toEqual(900000)
  })

  test.each([
    { start: 900_000, end: 899_000 },
    { start: -900_000, end: 0 },
    { start: 0, end: 0 }
  ])("the expiration timer will countdown from %d minutes", ({ start, end }) => {
    const store = createExpirationStore()

    const expirations = new Map<string, { sessionId: string; expirationTime: number; timeout: number }>()
    expirations.set("test-session-id", {
      sessionId: "test-session-id",
      expirationTime: Date.now() + start,
      timeout: 9999 * 60 * 1000 // this value is irrelevant
    })
    store.setState({ expirations })

    const result = renderHook(() => useSessionExpirationCounter("test-session-id"), {
      wrapper: ({ children }) => (
        <ExpirationMonitorContext.Provider value={store}>{children}</ExpirationMonitorContext.Provider>
      )
    })

    // Remaining time
    expect(result.result.current).toEqual(start)

    act(() => vi.advanceTimersByTime(1_000))

    // Remaining time will decrease by 1 second, but never go below 0
    expect(result.result.current).toEqual(end)
  })
})
