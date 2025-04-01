import { FieldSchema } from "@/lib/api"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { describe, expect, test, vitest } from "vitest"
import { NumberInput } from "./number_input"
import { buildField, DraftField } from "@/lib/utils"
import { useState } from "react"

const Wrapper = ({
  field,
  onChange: onChangeSpy
}: {
  field: DraftField
  onChange?: (value: number | null) => void
}) => {
  const [value, setValue] = useState(field)
  const onChange = (value: number | null) => {
    onChangeSpy?.(value)
    setValue({ ...field, value })
  }
  return <NumberInput field={value} onChange={onChange} />
}

const intSchema: FieldSchema = {
  type: "int",
  name: "Integer",
  description: "An integer.",
  default: null
}

const floatSchema: FieldSchema = {
  type: "float",
  name: "Float",
  description: "A float.",
  default: null
}

test("smoke test", () => {
  const field = buildField({
    schema: intSchema,
    key: intSchema.name,
    value: 0,
    version: null
  })
  render(<NumberInput field={field} />)
})

test.each([
  { defaultValue: null, expected: "" },
  { defaultValue: 1, expected: "1" }
])("default value $defaultValue", ({ defaultValue, expected }) => {
  const field = buildField({
    schema: { ...intSchema, default: defaultValue },
    key: intSchema.name,
    value: null,
    version: null
  })

  const { getByRole } = render(<NumberInput field={field} />)

  // NumberInput should have a spinbutton
  const input = getByRole("spinbutton")

  // NumberInput should display its default value as a placeholder with fallback to an empty string
  expect(input.getAttribute("value")).toBe("")
  expect(input.getAttribute("placeholder")).toBe(expected)
})

test("spinner buttons have aria-controls attribute", () => {
  const field = buildField({
    schema: intSchema,
    key: intSchema.name,
    value: 0,
    version: null
  })
  const output = render(<NumberInput id="number" field={field} />)

  const target = output.container.querySelector<HTMLInputElement>("input[id]")
  expect(target).not.toBeNull()
  expect(target?.id).toBe("number")

  const buttons = output.container.querySelectorAll<HTMLButtonElement>("button[aria-controls]")
  expect(buttons.length).toBe(2)
})

describe("sanitizes input from non-numeric characters", () => {
  test.each<{ schema: FieldSchema; expectedValue: number }>([
    { schema: floatSchema, expectedValue: -1.23 },
    { schema: intSchema, expectedValue: -123 }
  ])("type = $type", async ({ schema, expectedValue }) => {
    const field = buildField({
      schema,
      key: intSchema.name,
      value: null,
      version: null
    })
    const onChange = vitest.fn()
    const output = render(<Wrapper onChange={onChange} field={field} />)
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
    // When null, the value defaults to 0 and then performs increment
    { from: null, to: 1, action: "{arrowup}" },
    { from: null, to: -1, action: "{arrowdown}" },
    { from: 0, to: 1, action: "{arrowup}" },
    { from: 0, to: -1, action: "{arrowdown}" }
  ])("from $from to $to on $action", async ({ from, to, action }) => {
    const field = buildField({
      schema: intSchema,
      key: intSchema.name,
      value: from,
      version: null
    })

    const onChange = vitest.fn()
    const output = render(<Wrapper onChange={onChange} field={field} />)
    const input = output.container.querySelector<HTMLInputElement>("input")
    if (!input) throw new Error("input not found")

    await userEvent.type(input, action)

    expect(onChange).toHaveBeenCalledTimes(1)
    expect(onChange).toHaveBeenCalledWith(to)
  })
})

test("clearing the value should set the value to null", async () => {
  const onChange = vitest.fn()
  const field = buildField({
    schema: intSchema,
    key: intSchema.name,
    value: 1,
    version: null
  })

  const { getByRole } = render(<Wrapper field={field} onChange={onChange} />)
  const element = getByRole("spinbutton")

  // User interaction
  await userEvent.type(element, "{backspace}")

  // onChange is called with `null`
  expect(onChange).toHaveBeenLastCalledWith(null)
})

test.each([
  { value: 1, input: "1", schema: intSchema },
  { value: 12, input: "12", schema: intSchema },
  { value: 123, input: "123", schema: intSchema },
  { value: 1234, input: "1234", schema: intSchema },
  { value: null, input: "", schema: intSchema },
  { value: 0, input: "0", schema: intSchema },
  { value: -0, input: "0", schema: intSchema },
  { value: -1, input: "-1", schema: intSchema },
  { value: -12, input: "-12", schema: intSchema },
  { value: -123, input: "-123", schema: intSchema },
  { value: 1, input: "1", schema: floatSchema },
  { value: 12, input: "12", schema: floatSchema },
  { value: 123, input: "123", schema: floatSchema },
  { value: 1234, input: "1234", schema: floatSchema },
  { value: null, input: "", schema: floatSchema },
  { value: 0, input: "0", schema: floatSchema },
  { value: -0, input: "0", schema: floatSchema },
  { value: -1, input: "-1", schema: floatSchema },
  { value: -12, input: "-12", schema: floatSchema },
  { value: -123, input: "-123", schema: floatSchema }
])('NumberInput renders the value `$value` as `"$input"`', async ({ value, input, schema }) => {
  const field = buildField({
    schema,
    key: intSchema.name,
    value,
    version: null
  })
  const { findByRole } = render(<Wrapper field={field} />)

  const element = await findByRole("spinbutton")

  expect(element.getAttribute("value")).toBe(input)
})

test.each([
  { value: 1, input: "1", end: "1", schema: intSchema },
  { value: 12, input: "12", end: "12", schema: intSchema },
  { value: 123, input: "123", end: "123", schema: intSchema },
  { value: 1234, input: "1234", end: "1234", schema: intSchema },
  { value: null, input: " ", end: "", schema: intSchema },
  { value: null, input: "-", end: "-", schema: intSchema },
  { value: -0, input: "-0", end: "-0", schema: intSchema },
  { value: -1, input: "-1", end: "-1", schema: intSchema },
  { value: -12, input: "-12", end: "-12", schema: intSchema },
  { value: -123, input: "-123", end: "-123", schema: intSchema },
  // int type given "1.2" will be "11" because the period will be discarded while typing
  { value: 12, input: "1.2", end: "12", schema: intSchema },
  // Floats
  { value: 1.0, input: "1", end: "1", schema: floatSchema },
  { value: 1.0, input: "1.", end: "1.", schema: floatSchema },
  { value: 1.0, input: "1.0", end: "1.0", schema: floatSchema },
  { value: 1.1, input: "1.1", end: "1.1", schema: floatSchema },
  { value: 12.0, input: "12", end: "12", schema: floatSchema },
  { value: 123.0, input: "123", end: "123", schema: floatSchema },
  { value: 1234.0, input: "1234", end: "1234", schema: floatSchema },
  { value: null, input: " ", end: "", schema: floatSchema },
  { value: null, input: "-", end: "-", schema: floatSchema },
  { value: -0.0, input: "-0", end: "-0", schema: floatSchema },
  { value: -0.0, input: "-0.", end: "-0.", schema: floatSchema },
  { value: -0.0, input: "-0.0", end: "-0.0", schema: floatSchema },
  { value: -1.0, input: "-1", end: "-1", schema: floatSchema },
  { value: -12.0, input: "-12", end: "-12", schema: floatSchema },
  { value: -123.0, input: "-123", end: "-123", schema: floatSchema },
  // TODO: should only be able to enter a period once
  { value: -123.0, input: "-123...........", end: "-123...........", schema: floatSchema }
])(
  "NumberInput($schema.type) calls onChange($value) when given user input `$input`",
  async ({ value, input, end, schema }) => {
    const field = buildField({
      schema,
      key: intSchema.name,
      value: null,
      version: null
    })
    const onChange = vitest.fn()

    const { findByRole } = render(<Wrapper field={field} onChange={onChange} />)

    const element = await findByRole("spinbutton")

    await userEvent.type(element, input)

    // onChange is called last with the final input
    expect(onChange).toHaveBeenLastCalledWith(value)

    // onChange is called as many times as there are letters in the input
    expect(onChange).toHaveBeenCalledTimes(input.length)

    expect(element.getAttribute("value")).toBe(end)
  }
)

test.each([{ input: "The Great Gatsby" }, { input: "\n", onChangeTimes: 0 }])(
  "NumberInput does not call onChange with invalid input `$input`",
  async ({ input, onChangeTimes }) => {
    const field = buildField({
      schema: intSchema,
      key: intSchema.name,
      value: 0,
      version: null
    })
    const onChange = vitest.fn()

    const { findByRole } = render(<Wrapper field={field} onChange={onChange} />)

    const element = await findByRole("spinbutton")

    await userEvent.type(element, input)

    // Ensure onChange is called for each character
    // we use onChangeTimes parameter for special cases like \n which are sanitzed from the inputs
    expect(onChange).toHaveBeenCalledTimes(onChangeTimes ?? input.length)

    if ((onChangeTimes ?? 0) > 0) {
      for (const [index] of Array.from(input).entries()) {
        expect(onChange).toHaveBeenNthCalledWith(index + 1, null)
      }
    }

    expect(element.getAttribute("value")).toBe("0")
  }
)
