import { afterEach, beforeEach, describe, expect, it, vi } from "vitest"
import { useCounter } from "./use_counter"
import { customRenderHook as renderHook } from "@/test/utils"
import { act } from "@/test/utils"

describe("useCounter", () => {
  beforeEach(() => vi.useFakeTimers())

  afterEach(() => vi.resetAllMocks())

  it("should initialize with default values", () => {
    const { result } = renderHook(() => useCounter())

    // Start at 0
    expect(result.current).toBe(0)

    for (const i of [1, 2, 3]) {
      // Fast-forward 1 second
      act(() => vi.advanceTimersByTime(1000))

      // Should have incremented by 1.
      expect(result.current).toBe(i)
    }
  })
})
