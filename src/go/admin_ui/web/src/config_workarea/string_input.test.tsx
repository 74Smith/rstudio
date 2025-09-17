import { FieldSchema } from "@/lib/api"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { expect, test, vitest } from "vitest"
import { StringInput } from "./string_input"
import { buildField, DraftField } from "@/lib/utils"
import { useState } from "react"

// StringInput component with managed state
const Wrapper = ({
  field,
  onChange: onChangeSpy
}: {
  field: DraftField
  onChange?: (value: string | null) => void
}) => {
  const [value, setValue] = useState(field)
  const onChange = (value: string | null) => {
    onChangeSpy?.(value)
    setValue({ ...field, value })
  }
  return <StringInput field={value} onChange={onChange} />
}

const schema: FieldSchema = {
  name: "Title",
  description: "The title of the film.",
  type: "string",
  default: ""
}

test("smoke test", () => {
  const field = buildField({
    schema,
    key: schema.name,
    value: ""
  })
  render(<StringInput field={field} />)
})

test.each([null, "Hello"])("default value %s", (defaultValue) => {
  const field = buildField({
    schema: { ...schema, default: defaultValue },
    key: schema.name,
    value: null
  })

  const { getByRole } = render(<StringInput field={field} />)

  // StringInput should have a textbox
  const input = getByRole("textbox")

  // StringInput should display its default value as a placeholder with fallback to an empty string
  expect(input.getAttribute("value")).toEqual("")
  expect(input.getAttribute("placeholder")).toEqual(defaultValue ?? "")
})

test("sanitizes input from \\r and \\n", async () => {
  const field = buildField({
    schema,
    key: schema.name,
    value: null
  })
  const onChange = vitest.fn()
  const { findByRole } = render(<Wrapper onChange={onChange} field={field} />)
  const input = await findByRole("textbox")

  // User typing...
  const value = "he\nll\ro"
  await userEvent.type(input, value)

  expect(onChange).toHaveBeenNthCalledWith(1, "h")
  expect(onChange).toHaveBeenNthCalledWith(2, "he")
  expect(onChange).toHaveBeenNthCalledWith(3, "hel")
  expect(onChange).toHaveBeenNthCalledWith(4, "hell")
  expect(onChange).toHaveBeenNthCalledWith(5, "hello")
  expect(onChange).toHaveBeenLastCalledWith("hello")
  expect(onChange).not.toHaveBeenCalledWith("\n")
  expect(onChange).not.toHaveBeenCalledWith("\r")
})

test.each([
  { title: null, expected: "" },
  { title: "T" },
  { title: "Th" },
  { title: "The" },
  { title: "The G" },
  { title: "The Gr" },
  { title: "The Gre" },
  { title: "The Grea" },
  { title: "The Great" },
  { title: "The Great G" },
  { title: "The Great Gatsby" }
])("StringInput renders the value $title", async ({ title, expected }) => {
  const field = buildField({
    schema,
    key: schema.name,
    value: title
  })
  const { findByRole } = render(<Wrapper field={field} />)
  const input = await findByRole("textbox")

  expect(input.getAttribute("value")).toEqual(title ?? expected)
})

test.each([
  { input: "T" },
  { input: "Th" },
  { input: "The" },
  { input: "The G" },
  { input: "The Gr" },
  { input: "The Gre" },
  { input: "The Grea" },
  { input: "The Great" }
])("StringInput calls onChange with user input `$input`", async ({ input }) => {
  const onChange = vitest.fn()
  const field = buildField({
    schema,
    key: schema.name,
    value: null
  })

  const { findByRole } = render(<Wrapper field={field} onChange={onChange} />)
  const element = await findByRole("textbox")

  // User interaction
  await userEvent.type(element, input)

  // onChange is called once for each letter
  for (const [index] of Array.from(input).entries()) {
    expect(onChange).toHaveBeenNthCalledWith(index + 1, input.substring(0, index + 1))
  }
  // onChange is called last with the final input
  expect(onChange).toHaveBeenLastCalledWith(input)

  // onChange is called as many times as there are letters in the input
  expect(onChange).toHaveBeenCalledTimes(input.length)
})

test("clearing the value should set the value to null", async () => {
  const onChange = vitest.fn()
  const field = buildField({
    schema,
    key: schema.name,
    value: "a"
  })

  const { getByRole } = render(<Wrapper field={field} onChange={onChange} />)
  const element = getByRole("textbox")

  // User interaction
  await userEvent.type(element, "{backspace}")

  // onChange is called with `null`
  expect(onChange).toHaveBeenLastCalledWith(null)
})

test("whitespace is trimmed on blur", async () => {
  const onChange = vitest.fn()
  const field = buildField({
    schema,
    key: schema.name,
    value: null
  })

  const { getByRole } = render(<Wrapper field={field} onChange={onChange} />)
  const element = getByRole("textbox")

  // User interaction
  await userEvent.type(element, "   Hello, world!   ")

  // onChange is called with the whitespace while the user is typing
  expect(onChange).toHaveBeenLastCalledWith("   Hello, world!   ")

  // Change focus (blur event fired)
  await userEvent.tab()

  // onChange is called with the whitespace trimmed
  expect(onChange).toHaveBeenLastCalledWith("Hello, world!")
})

test.each([{ input: "\r" }, { input: "\n" }])(
  "StringInput does not call onChange with invalid input `$input`",
  async ({ input }) => {
    const onChange = vitest.fn()
    const field = buildField({
      schema,
      key: schema.name,
      value: ""
    })
    const { findByRole } = render(<StringInput field={field} onChange={onChange} />)
    const element = await findByRole("textbox")

    // User interaction
    await userEvent.type(element, input)

    // No onChange events are called.
    expect(onChange).not.toHaveBeenCalled()
  }
)

test("Secure StringInput includes a toggle for plain text if secure", async () => {
  const field = buildField({
    schema: { ...schema, secure: true },
    key: schema.name,
    value: "hidden"
  })

  const { findByLabelText } = render(<StringInput field={field} />)

  const button = await findByLabelText("Show plain text")
  expect(button).not.toBeNull()
})

test("Secure StringInput omits a toggle for plain text if secure is false or undefined", async () => {
  let field = buildField({
    schema: { ...schema, secure: false },
    key: schema.name,
    value: "hidden"
  })

  let { findByLabelText } = render(<StringInput field={field} />)

  await expect(findByLabelText("Show plain text", {}, { timeout: 10 })).rejects.toThrow()

  field = buildField({
    schema: { ...schema },
    key: schema.name,
    value: "hidden"
  })

  findByLabelText = render(<StringInput field={field} />).findByLabelText

  await expect(findByLabelText("Show plain text", {}, { timeout: 10 })).rejects.toThrow()
})

test("Secure StringInput can toggle between secure and plain text", async () => {
  const field = buildField({
    schema: { ...schema, secure: true },
    key: schema.name,
    value: "hidden"
  })

  const { findByLabelText, findByRole } = render(<StringInput field={field} />)

  const input = await findByRole("textbox")

  expect(input.getAttribute("type")).toBe("password")

  const button = await findByLabelText("Show plain text")
  await userEvent.click(button)

  expect(input.getAttribute("type")).toBe("text")

  await userEvent.click(button)
  expect(input.getAttribute("type")).toBe("password")
})
