import { expect, test, vitest } from "vitest"
import { Field } from "./field"
import { render } from "@testing-library/react"
import { userEvent } from "@testing-library/user-event"
import { buildField, DraftField } from "@/lib/utils"
import { FieldSchema } from "@/lib/api"

const schema: FieldSchema = {
  name: "Test",
  default: "",
  description: "Test description",
  type: "string"
}

test("smoke test", () => {
  const field: DraftField = {
    type: "field",
    key: "foo",
    value: "",
    version: "0"
  }

  render(<Field schema={schema} value={field} />)
})

test("generates id and applies to both label and input", () => {
  const field: DraftField = {
    type: "field",
    key: "foo",
    value: "",
    version: "0"
  }

  const output = render(<Field schema={schema} value={field} />)

  const label = output.container.querySelector<HTMLLabelElement>("label")
  const input = output.container.querySelector<HTMLInputElement>("input")

  expect(label?.htmlFor).toBe(input?.id)
})

test("field forwards changes", async () => {
  const field: DraftField = buildField({
    key: "foo",
    value: "",
    version: "0"
  })
  const onChange = vitest.fn()
  const output = render(<Field schema={schema} value={field} onChange={onChange} />)

  const input = await output.findByLabelText("Test")

  const value = "This is a test value"
  await userEvent.type(input, value)

  // onChange is called once for each keypress
  expect(onChange).toHaveBeenCalledTimes(value.length)

  // onChange is called once for each keypress. Since we are not "updating" the
  // field with the onChange callback, each new character will look like it's
  // starting from scratch
  for (const [index, char] of Array.from(value).entries()) {
    expect(onChange).toHaveBeenNthCalledWith(index + 1, {
      ...field,
      value: char,
      remove: false,
      dirty: false, // TODO: is this right?
      errors: undefined
    })
  }
})

test("<Field> with an error prop", async () => {
  const field: DraftField = buildField({
    key: "Test",
    value: "foo",
    version: "bar",
    errors: [{ level: "error", message: "Invalid value." }]
  })
  const onChange = vitest.fn()
  const { findByText } = render(<Field schema={schema} value={field} onChange={onChange} />)

  // It renders the error
  const error = await findByText("Invalid value.")
  expect(error).toBeDefined()
})
