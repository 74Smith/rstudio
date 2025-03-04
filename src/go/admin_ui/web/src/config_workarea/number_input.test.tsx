import { test, expect, describe, vitest } from "vitest"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { NumberInput } from "./number_input"
import { FieldSchemaType } from "@/lib/api"

test("smoke test", () => {
  render(<NumberInput />)
})

test("spinner buttons have aria-controls attribute", () => {
  const output = render(<NumberInput id="number" />)

  const target = output.container.querySelector<HTMLInputElement>("input[id]")
  expect(target).not.toBeNull()
  expect(target?.id).toBe("number")

  const buttons = output.container.querySelectorAll<HTMLButtonElement>("button[aria-controls]")
  expect(buttons.length).toBe(2)
})

describe("sanitizes input from non-numeric characters", () => {
  test.each<{ type: FieldSchemaType; expectedValue: string }>([
    { type: "float", expectedValue: "-1.23" },
    { type: "int", expectedValue: "-123" }
  ])("type = $type", async ({ type, expectedValue }) => {
    const onChange = vitest.fn()
    const output = render(<NumberInput type={type} onChange={onChange} />)
    const input = output.container.querySelector<HTMLInputElement>("input")
    if (!input) throw new Error("input not found")

    const value = "h-e1.23llo"
    await userEvent.type(input, value)

    expect(onChange).toHaveBeenCalledTimes(value.length)
    expect(onChange).toHaveBeenLastCalledWith(expectedValue)
  })
})

describe("arrow keys increment and decrement the value", () => {
  test.each([
    { from: undefined, to: "0", action: "{arrowup}" },
    { from: undefined, to: "0", action: "{arrowdown}" },
    { from: "0", to: "1", action: "{arrowup}" },
    { from: "0", to: "-1", action: "{arrowdown}" }
  ])("from $from to $to on $action", async ({ from, to, action }) => {
    const onChange = vitest.fn()
    const output = render(<NumberInput value={from} onChange={onChange} />)
    const input = output.container.querySelector<HTMLInputElement>("input")
    if (!input) throw new Error("input not found")

    await userEvent.type(input, action)

    expect(onChange).toHaveBeenCalledTimes(1)
    expect(onChange).toHaveBeenCalledWith(to)
  })
})
