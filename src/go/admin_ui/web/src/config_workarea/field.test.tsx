import { expect, test, vitest } from "vitest"
import { Field } from "./field"
import { render } from "@testing-library/react"
import { userEvent } from "@testing-library/user-event"

test("smoke test", () => {
  render(
    <Field
      schema={{
        name: "Test",
        default: "",
        description: "Test description",
        type: "string"
      }}
      value={{
        value: "",
        version: "0"
      }}
    />
  )
})

test("generates id and applies to both label and input", () => {
  const output = render(
    <Field
      schema={{
        name: "Test",
        default: "",
        description: "Test description",
        type: "string"
      }}
      value={{
        value: "",
        version: "0"
      }}
    />
  )

  const label = output.container.querySelector<HTMLLabelElement>("label")
  const input = output.container.querySelector<HTMLInputElement>("input")

  expect(label?.htmlFor).toBe(input?.id)
})

test("field forwards changes", async () => {
  const onChange = vitest.fn()
  const output = render(
    <Field
      schema={{
        name: "Test",
        default: "",
        description: "Test description",
        type: "string"
      }}
      value={{
        value: "",
        version: "0"
      }}
      onChange={onChange}
    />
  )

  const input = await output.findByLabelText("Test")

  const value = "This is a test value"
  await userEvent.type(input, value)

  for (const [index, char] of Array.from(value).entries()) {
    expect(onChange).toHaveBeenNthCalledWith(index + 1, char)
  }
})
