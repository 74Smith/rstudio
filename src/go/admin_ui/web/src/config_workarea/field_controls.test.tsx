import { test, describe, expect, vitest } from "vitest"
import { render } from "@testing-library/react"
import { FieldControls } from "./field_controls"
import userEvent from "@testing-library/user-event"

describe("visibility", () => {
  test("all controls visible by default", () => {
    const output = render(<FieldControls />)

    const undo = output.getByLabelText("Reset changes")
    const clear = output.getByLabelText("Clear field")

    expect(undo).not.toBeNull()
    expect(clear).not.toBeNull()

    expect(undo.getAttribute("disabled")).toBeNull()
    expect(clear.getAttribute("disabled")).toBeNull()
  })

  test.each([
    { showUndo: false, showClear: false },
    { showUndo: true, showClear: false },
    { showUndo: false, showClear: true },
    { showUndo: true, showClear: true }
  ])("visibility: showUndo: $showUndo, showClear: $showClear", ({ showUndo, showClear }) => {
    const output = render(<FieldControls showUndo={showUndo} showClear={showClear} />)

    const undo = output.queryByLabelText("Reset changes")
    const clear = output.queryByLabelText("Clear field")

    if (showUndo) {
      expect(undo).toBeDefined()
    } else {
      expect(undo).toBeNull()
    }

    if (showClear) {
      expect(clear).toBeDefined()
    } else {
      expect(clear).toBeNull()
    }
  })
})

describe("enablement", () => {
  test.each([
    { enableUndo: false, enableClear: false },
    { enableUndo: true, enableClear: false },
    { enableUndo: false, enableClear: true },
    { enableUndo: true, enableClear: true }
  ])("enablement: enableUndo: $enableUndo, enableClear: $enableClear", async ({ enableUndo, enableClear }) => {
    const onUndo = vitest.fn()
    const onMarkClear = vitest.fn()
    const output = render(
      <FieldControls enableUndo={enableUndo} onUndo={onUndo} enableClear={enableClear} onMarkClear={onMarkClear} />
    )

    const undo = output.queryByLabelText("Reset changes")
    const clear = output.queryByLabelText("Clear field")
    if (!clear || !undo) {
      throw new Error("Controls not found")
    }

    expect(undo).toBeDefined()
    expect(clear).toBeDefined()

    expect(undo.getAttribute("disabled")).toBe(enableUndo ? null : "")
    await userEvent.click(undo)
    expect(onUndo).toHaveBeenCalledTimes(enableUndo ? 1 : 0)

    expect(clear.getAttribute("disabled")).toBe(enableClear ? null : "")
    await userEvent.click(clear)
    expect(onMarkClear).toHaveBeenCalledTimes(enableClear ? 1 : 0)
  })
})
