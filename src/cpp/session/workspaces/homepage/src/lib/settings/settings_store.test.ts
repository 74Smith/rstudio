import { describe, expect, it } from "vitest"
import { useShallow } from "zustand/shallow"
import { log } from "../logging"
import { useSettingsStore } from "./settings_store"
import { act, customRenderHook as renderHook } from "@/test/utils"

describe("settings_store", () => {
  it("autoJoin", () => {
    const { result: autoJoin } = renderHook(() => useSettingsStore((state) => state.autoJoin))
    const { result: setAutoJoin } = renderHook(() => useSettingsStore((state) => state.setAutoJoin))

    // Default true
    expect(autoJoin.current).toBe(true)

    // Mutate it
    act(() => setAutoJoin.current(false))

    // Now false
    expect(autoJoin.current).toBe(false)
  })

  it("sessionNotify", () => {
    const { result } = renderHook(() =>
      useSettingsStore(
        useShallow((state) => ({ setSessionNotify: state.setSessionNotify, sessionNotify: state.sessionNotify }))
      )
    )

    // Default false
    expect(result.current.sessionNotify).toBe(false)

    // Mutate it
    act(() => result.current.setSessionNotify(true))

    // Now true
    expect(result.current.sessionNotify).toBe(true)
  })

  it("statusUpdateVerbosity", () => {
    const { result } = renderHook(() =>
      useSettingsStore(
        useShallow((state) => ({
          setStatusUpdateVerbosity: state.setStatusUpdateVerbosity,
          statusUpdateVerbosity: state.statusUpdateVerbosity
        }))
      )
    )

    // Default "off"
    expect(result.current.statusUpdateVerbosity).toBe("off")

    // Mutate it
    act(() => result.current.setStatusUpdateVerbosity("polite"))

    // Now "polite"
    expect(result.current.statusUpdateVerbosity).toBe("polite")
  })

  it("theme", () => {
    const { result } = renderHook(() =>
      useSettingsStore(useShallow((state) => ({ setTheme: state.setTheme, theme: state.theme })))
    )

    // Default "system"
    expect(result.current.theme).toBe("system")

    // Mutate it
    act(() => result.current.setTheme("dark"))

    // Now "dark""
    expect(result.current.theme).toBe("dark")
  })

  it("notifyForSessions", () => {
    const { result } = renderHook(() =>
      useSettingsStore(
        useShallow((state) => ({
          setNotifyForSessions: state.setNotifyForSessions,
          clearNotifyForSessions: state.clearNotifyForSessions,
          notifyForSessions: state.notifyForSessions
        }))
      )
    )

    // Default empty
    expect(result.current.notifyForSessions.size).toBe(0)

    // Mutate it
    act(() => result.current.setNotifyForSessions(["session1", "session2"]))

    // Now has two items
    // Note that the value will not be the same array because we pass it through a Set to remove duplicate values.
    expect(Array.from(result.current.notifyForSessions)).toStrictEqual(["session1", "session2"])

    act(() => result.current.clearNotifyForSessions(["session2"]))

    // Now has just one item
    expect(Array.from(result.current.notifyForSessions)).toStrictEqual(["session1"])
  })

  it("freshSessions", () => {
    const { result } = renderHook(() =>
      useSettingsStore(
        useShallow((state) => ({
          markSessionFresh: state.markSessionFresh,
          markSessionUsed: state.markSessionUsed,
          freshSessions: state.freshSessions
        }))
      )
    )

    // Default empty
    expect(result.current.freshSessions.size).toBe(0)

    // Mark a session fresh
    act(() => result.current.markSessionFresh("session1"))

    // Now has one fresh session
    expect(Array.from(result.current.freshSessions)).toStrictEqual(["session1"])

    // Mark it used
    act(() => result.current.markSessionUsed("session1"))

    // Now empty again
    expect(result.current.freshSessions.size).toBe(0)
  })

  it("abnormalExitsLastChecked", () => {
    const { result } = renderHook(() =>
      useSettingsStore(
        useShallow((state) => ({
          abnormalExitsLastChecked: state.abnormalExitsLastChecked,
          setAbnormalExitsLastChecked: state.setAbnormalExitsLastChecked
        }))
      )
    )

    // Get the default value
    const defaultTime = result.current.abnormalExitsLastChecked

    // Mutate it
    const newTimestamp = Date.now()
    act(() => result.current.setAbnormalExitsLastChecked(newTimestamp))

    // Now updated
    expect(result.current.abnormalExitsLastChecked).not.toEqual(defaultTime)
    expect(result.current.abnormalExitsLastChecked).toEqual(newTimestamp)
  })

  it("dismissedUserLimitToast", () => {
    const { result } = renderHook(() =>
      useSettingsStore(
        useShallow((state) => ({
          dismissedUserLimitToast: state.dismissedUserLimitToast,
          setDismissedUserLimitToast: state.setDismissedUserLimitToast
        }))
      )
    )

    // Default 0
    expect(result.current.dismissedUserLimitToast).toBe(0)

    log.debug(localStorage.key(0))

    // Mutate it
    const timestamp = Date.now()
    act(() => result.current.setDismissedUserLimitToast(timestamp))

    // Now updated
    expect(result.current.dismissedUserLimitToast).toBe(timestamp)
  })
})
