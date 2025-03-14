import { FieldSchema } from "@/lib/api"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { expect, test, vitest } from "vitest"
import { StringInput } from "./string_input"

const schema: FieldSchema = {
  name: "Title",
  description: "The title of the film.",
  type: "string",
  default: ""
}

test("smoke test", () => {
  render(<StringInput schema={schema} />)
})

test("sanitizes input from \\r and \\n", async () => {
  // this test doesn't actually do anything

  const onChange = vitest.fn()
  const output = render(<StringInput onChange={onChange} schema={schema} />)
  const input = output.container.querySelector<HTMLInputElement>("input")
  if (!input) throw new Error("input not found")

  const value = "he\nll\ro"
  await userEvent.type(input, value)

  expect(onChange).toHaveBeenLastCalledWith(value.replace(/[\r\n]/g, ""))
  expect(onChange).not.toHaveBeenCalledWith("\n")
  expect(onChange).not.toHaveBeenCalledWith("\r")
})

test.each([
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
])("StringInput renders the value $title", async ({ title }) => {
  const { findByRole } = render(<StringInput value={title} schema={schema} />)

  const input = await findByRole("textbox")

  expect(input.getAttribute("value")).toEqual(title)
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

  const schema: FieldSchema = {
    name: "Title",
    description: "The title of the film.",
    type: "string",
    default: ""
  }
  const { findByRole } = render(<StringInput schema={schema} onChange={onChange} />)

  const element = await findByRole("textbox")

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

test.each([{ input: "\r" }, { input: "\n" }])(
  "StringInput does not call onChange with invalid input `$input`",
  async ({ input }) => {
    const onChange = vitest.fn()

    const schema: FieldSchema = {
      name: "Title",
      description: "The title of the film.",
      type: "string",
      default: ""
    }
    const { findByRole } = render(<StringInput schema={schema} onChange={onChange} />)

    const element = await findByRole("textbox")

    await userEvent.type(element, input)

    expect(onChange).not.toHaveBeenCalled()
  }
)
