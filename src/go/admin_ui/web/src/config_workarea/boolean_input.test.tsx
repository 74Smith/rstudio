import { test, describe, expect, vitest } from "vitest"
import { render } from "@testing-library/react"
import { BooleanInput } from "./boolean_input"
import userEvent from "@testing-library/user-event"

describe("tri-state state transitions", () => {
  test.each([
    { from: undefined, to: false },
    { from: false, to: true },
    { from: true, to: false }
  ])("From $from to $to", async ({ from, to }) => {
    const onChange = vitest.fn()
    const output = render(<BooleanInput value={from} onChange={onChange} />)

    const button = output.getByRole("switch")

    expect(button.dataset.state).toBe(from === undefined ? "unset" : from ? "checked" : "unchecked")

    await userEvent.click(button)

    expect(onChange).toHaveBeenCalledWith(to)
  })
})
