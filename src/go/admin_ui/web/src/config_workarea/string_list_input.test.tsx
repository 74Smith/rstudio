import { FieldSchema } from "@/lib/api"
import { buildField, DraftField } from "@/lib/utils"
import { render } from "@testing-library/react"
import { userEvent } from "@testing-library/user-event"
import { useState } from "react"
import { describe, expect, test, vitest } from "vitest"
import { StringListInput } from "./string_list_input"

// StringListInput component with managed state
const Wrapper = ({
  field,
  onChange: onChangeSpy
}: {
  field: DraftField
  onChange?: (value: string[] | null) => void
}) => {
  const [value, setValue] = useState(field)
  const onChange = (value: string[] | null) => {
    onChangeSpy?.(value)
    setValue({ ...field, value })
  }
  return <StringListInput field={value} onChange={onChange} />
}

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
    value: [""]
  })
  render(<StringListInput field={field} />)
})

describe("default and empty states", () => {
  test("Renders empty input given a null value", () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: null
    })
    const { container } = render(<StringListInput field={field} />)

    const inputs = container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test("Renders empty input given empty array", () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: []
    })
    const { container } = render(<StringListInput field={field} />)

    const inputs = container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test.each([null, []])("Renders empty input given a null value and an empty default value", (value) => {
    const field = buildField({
      schema: { ...schema, default: value },
      key: schema.name,
      value: null
    })
    const { container } = render(<StringListInput field={field} />)

    const inputs = container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test("Renders empty input given array with empty string", () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: [""]
    })
    const { container } = render(<StringListInput field={field} />)

    const inputs = container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test("clearing the values should set the value to null", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: ["abc", "c"]
    })
    const onChange = vitest.fn()
    const user = userEvent.setup()
    const { container } = render(<Wrapper field={field} onChange={onChange} />)

    const [input1, input2] = container.querySelectorAll("input")

    // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
    if (!input1 || !input2) throw new Error("Input not found")

    await user.type(input1, "{backspace}")
    await user.type(input1, "{backspace}")
    await user.type(input1, "{backspace}")
    await user.type(input2, "{backspace}")

    expect(onChange).toHaveBeenNthCalledWith(1, ["ab", "c"])
    expect(onChange).toHaveBeenNthCalledWith(2, ["a", "c"])
    expect(onChange).toHaveBeenNthCalledWith(3, ["", "c"])
    expect(onChange).toHaveBeenNthCalledWith(4, null)
  })
})

describe("adding, updating, and removing items", () => {
  test("Add item to empty input", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: []
    })
    const onChange = vitest.fn()
    const { getByLabelText } = render(<StringListInput onChange={onChange} field={field} />)

    const add = getByLabelText("Add item")

    await userEvent.click(add)

    // The field always has an array with at least one value,
    // so add call will result in an array with two empty values
    expect(onChange).toHaveBeenCalledWith(["", ""])
  })

  test("Add item to input with values", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: ["a", "b"]
    })
    const onChange = vitest.fn()
    const { getByLabelText } = render(<StringListInput field={field} onChange={onChange} />)

    const add = getByLabelText("Add item")

    await userEvent.click(add)

    // The field always has an array with at least one value,
    // so add call will result in an array with two empty values
    expect(onChange).toHaveBeenCalledWith(["a", "b", ""])
  })

  test("Can remove an item", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: ["a", "b", "c"]
    })
    const onChange = vitest.fn()
    const { container } = render(<StringListInput field={field} onChange={onChange} />)

    const remove = container.querySelector('input + button[aria-label="Remove item 2"]')
    if (!remove) throw new Error("Remove button not found")

    await userEvent.click(remove)

    expect(onChange).toHaveBeenCalledWith(["a", "c"])
  })

  test("Can update an item", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: ["a", "b", "c"]
    })
    const onChange = vitest.fn()
    const { container } = render(<StringListInput field={field} onChange={onChange} />)

    const input = container.querySelector("input")
    if (!input) throw new Error("Input not found")

    await userEvent.type(input, "d")

    expect(onChange).toHaveBeenCalledWith(["ad", "b", "c"])
  })
})

test("whitespace is trimmed on blur", async () => {
  const field = buildField({
    schema,
    key: schema.name,
    value: [""]
  })
  const onChange = vitest.fn()
  const { container } = render(<Wrapper field={field} onChange={onChange} />)

  const input = container.querySelector("input")
  if (!input) throw new Error("Input not found")

  // User interaction
  await userEvent.type(input, "   Hello world!   ")

  // onChange is called with the whitespace while the user is typing
  expect(onChange).toHaveBeenLastCalledWith(["   Hello world!   "])

  // Change focus (blur event fired)
  await userEvent.tab()

  // onChange is called with the whitespace trimmed
  expect(onChange).toHaveBeenLastCalledWith(["Hello world!"])
})
