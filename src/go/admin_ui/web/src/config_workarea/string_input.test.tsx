import { test, expect, vitest } from "vitest"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { StringInput } from "./string_input"

test("smoke test", () => {
  render(<StringInput />)
})

test("sanitizes input from \\r and \\n", async () => {
  // this test doesn't actually do anything

  const onChange = vitest.fn()
  const output = render(<StringInput onChange={onChange} />)
  const input = output.container.querySelector<HTMLInputElement>("input")
  if (!input) throw new Error("input not found")

  const value = "he\nll\ro"
  await userEvent.type(input, value)

  for (const [index, char] of Array.from(value)
    .filter((c) => /[^\r\n]/.test(c))
    .entries()) {
    expect(onChange).not.toHaveBeenNthCalledWith(index, char)
  }

  expect(onChange).not.toHaveBeenCalledWith("\n")
  expect(onChange).not.toHaveBeenCalledWith("\r")
})
