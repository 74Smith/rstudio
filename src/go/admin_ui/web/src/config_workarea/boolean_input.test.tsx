import { FieldSchema } from "@/lib/api"
import { buildField, DraftField } from "@/lib/utils"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { useState } from "react"
import { describe, expect, test, vitest } from "vitest"
import { BooleanInput } from "./boolean_input"

// StringInput component with managed state
const Wrapper = ({
  field,
  onChange: onChangeSpy
}: {
  field: DraftField
  onChange?: (value: boolean | null) => void
}) => {
  const [value, setValue] = useState(field)
  const onChange = (value: boolean | null) => {
    onChangeSpy?.(value)
    setValue({ ...field, value })
  }
  return <BooleanInput field={value} onChange={onChange} />
}

const schema: FieldSchema = {
  type: "boolean",
  name: "Boolean",
  description: "A boolean.",
  default: null
}

describe("<BooleanInput />", () => {
  test.each([
    { value: null, expected: "unset" },
    { value: false, expected: "unchecked" },
    { value: true, expected: "checked" }
  ])("renders $value properly", async ({ value, expected }) => {
    const field = buildField({
      schema,
      key: schema.name,
      value,
      version: null
    })
    const onChange = vitest.fn()
    const { findByRole } = render(<BooleanInput field={field} onChange={onChange} />)

    // Locator
    const component = await findByRole("switch")

    // Expect the data-state attribute is set correctly.
    expect(component.getAttribute("data-state")).toEqual(expected)
  })

  describe("tri-state state transitions", () => {
    test.each([
      { from: null, to: true, start: "unset", end: "checked" },
      { from: false, to: true, start: "unchecked", end: "checked" },
      { from: true, to: false, start: "checked", end: "unchecked" }
    ])("onChange is called from $from to $to", async ({ start, from, to, end }) => {
      const field = buildField({
        schema,
        key: schema.name,
        value: from,
        version: null
      })
      const onChange = vitest.fn()
      const { getByRole } = render(<Wrapper field={field} onChange={onChange} />)
      const button = getByRole("switch")

      expect(button.dataset.state).toBe(start)

      // Toggle the switch
      await userEvent.click(button)

      expect(onChange).toHaveBeenCalledWith(to)
      expect(button.dataset.state).toBe(end)
    })
  })
})
