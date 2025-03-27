import { expect, test, describe, vitest } from "vitest"
import { render } from "@testing-library/react"
import { userEvent } from "@testing-library/user-event"
import { StringListInput } from "./string_list_input"
import { FieldSchema } from "@/lib/api"
import { buildField } from "@/lib/utils"

const schema: FieldSchema = {
  type: "string-list",
  name: "String List",
  description: "A list of strings.",
  default: null
}

test("smoke test", () => {
  const field = buildField({
    schema,
    key: schema.name,
    value: [""],
    version: null
  })
  render(<StringListInput field={field} />)
})

describe("default and empty states", () => {
  test("Renders empty input given a null value", () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: null,
      version: null
    })
    const output = render(<StringListInput field={field} />)

    const inputs = output.container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test("Renders empty input given empty array", () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: [],
      version: null
    })
    const output = render(<StringListInput field={field} />)

    const inputs = output.container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test("Renders empty input given array with empty string", () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: [""],
      version: null
    })
    const output = render(<StringListInput field={field} />)

    const inputs = output.container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })
})

describe("adding, updating, and removing items", () => {
  test("Add item to empty input", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: [],
      version: null
    })
    const onChange = vitest.fn()
    const output = render(<StringListInput onChange={onChange} field={field} />)

    const add = output.getByLabelText("Add item")

    await userEvent.click(add)

    // The field always has an array with at least one value,
    // so add call will result in an array with two empty values
    expect(onChange).toHaveBeenCalledWith(["", ""])
  })

  test("Add item to input with values", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: ["a", "b"],
      version: null
    })
    const onChange = vitest.fn()
    const output = render(<StringListInput field={field} onChange={onChange} />)

    const add = output.getByLabelText("Add item")

    await userEvent.click(add)

    // The field always has an array with at least one value,
    // so add call will result in an array with two empty values
    expect(onChange).toHaveBeenCalledWith(["a", "b", ""])
  })

  test("Can remove an item", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: ["a", "b", "c"],
      version: null
    })
    const onChange = vitest.fn()
    const output = render(<StringListInput field={field} onChange={onChange} />)

    const remove = output.container.querySelector('input + button[aria-label="Remove item 2"]')
    if (!remove) throw new Error("Remove button not found")

    await userEvent.click(remove)

    expect(onChange).toHaveBeenCalledWith(["a", "c"])
  })

  test("Can update an item", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: ["a", "b", "c"],
      version: null
    })
    const onChange = vitest.fn()
    const output = render(<StringListInput field={field} onChange={onChange} />)

    const input = output.container.querySelector("input")
    if (!input) throw new Error("Input not found")

    await userEvent.type(input, "d")

    expect(onChange).toHaveBeenCalledWith(["ad", "b", "c"])
  })
})
