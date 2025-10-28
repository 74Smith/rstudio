import { FieldSchema } from "@/lib/api"
import { buildField, DraftField } from "@/lib/utils"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { useState } from "react"
import { beforeEach, describe, expect, test, vitest } from "vitest"
import { EnumInput } from "./enum_input"

// EnumInput component with managed state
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
  return <EnumInput field={value} onChange={onChange} />
}

const schema: FieldSchema = {
  type: "string",
  name: "Database Provider",
  description: "The database provider to use for the internal database.",
  default: "sqlite",
  constraints: {
    inList: ["sqlite", "postgresql"]
  }
}

beforeEach(() => {
  window.HTMLElement.prototype.hasPointerCapture = vitest.fn()
  window.HTMLElement.prototype.scrollIntoView = vitest.fn()
})

describe("Enum (Select) Input", () => {
  test("smoke test", () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: "sqlite"
    })
    render(<EnumInput field={field} />)
  })

  test("smoke test with empty inList", () => {
    const emptySchema = {
      ...schema,
      constraints: { inList: [] }
    }
    const field = buildField({
      schema: emptySchema,
      key: emptySchema.name,
      value: null
    })
    render(<EnumInput field={field} />)
  })

  test.each([
    { value: "sqlite", expectedDisplay: "sqlite" },
    { value: "postgresql", expectedDisplay: "postgresql" },
    { value: null, expectedDisplay: "sqlite" }
  ])("displays correct value: $value", async ({ value, expectedDisplay }) => {
    // this schema has a default of "sqlite" so value = null falls back to that
    const field = buildField({
      schema,
      key: schema.name,
      value
    })

    const { findByRole } = render(<EnumInput field={field} />)

    const select = await findByRole("combobox")

    expect(select.textContent).toBe(expectedDisplay)
  })

  test("displays custom default value", async () => {
    const customSchema = {
      ...schema,
      default: "custom-default"
    }
    const field = buildField({
      schema: customSchema,
      key: customSchema.name,
      value: null
    })

    const { findByRole } = render(<EnumInput field={field} />)

    const select = await findByRole("combobox")

    expect(select.textContent).toBe("custom-default")
  })

  test('displays null value + null default value as "Unset"', async () => {
    const customSchema = {
      ...schema,
      default: null
    }
    const field = buildField({
      schema: customSchema,
      key: customSchema.name,
      value: null
    })

    const { findByRole } = render(<EnumInput field={field} />)

    const select = await findByRole("combobox")

    expect(select.textContent).toBe("Unset")
  })

  test.each([
    { from: null, to: "sqlite" },
    { from: null, to: "postgresql" },
    { from: "sqlite", to: "postgresql" },
    { from: "postgresql", to: "sqlite" }
  ])("changes selection from $from to $to", async ({ from, to }) => {
    const field = buildField({
      schema,
      key: schema.name,
      value: from
    })

    const onChange = vitest.fn()

    const { findByRole, getAllByRole } = render(<Wrapper field={field} onChange={onChange} />)

    const select = await findByRole("combobox")
    await userEvent.click(select)

    const options = getAllByRole("option")
    const option = options.find((opt) => opt.textContent === to)
    if (!option) {
      throw new Error(`Option with text ${to} not found`)
    }
    await userEvent.click(option)

    expect(onChange).toHaveBeenCalledWith(to)
  })

  // Test disabled state
  test("can be disabled", async () => {
    const field = buildField({
      schema,
      key: schema.name,
      value: "sqlite"
    })

    const { findByRole } = render(<EnumInput field={field} disabled={true} />)

    const select = await findByRole("combobox")

    expect(select.getAttribute("disabled")).not.toBeNull()
  })
})
