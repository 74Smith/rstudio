import { test, describe, expect, vitest } from "vitest"
import { render } from "@testing-library/react"
import { BooleanInput } from "./boolean_input"
import userEvent from "@testing-library/user-event"
import { FieldSchema } from "@/lib/api"
import { buildField } from "@/lib/utils"

const schema: FieldSchema = {
  type: "boolean",
  name: "Boolean",
  description: "A boolean.",
  default: null
}

describe("tri-state state transitions", () => {
  test.each([
    { from: undefined, to: true },
    { from: false, to: true },
    { from: true, to: false }
  ])("From $from to $to", async ({ from, to }) => {
    const field = buildField({
      schema,
      key: schema.name,
      value: from,
      version: null
    })
    const onChange = vitest.fn()
    const output = render(<BooleanInput field={field} onChange={onChange} />)

    const button = output.getByRole("switch")

    expect(button.dataset.state).toBe(from === undefined ? "unset" : from ? "checked" : "unchecked")

    await userEvent.click(button)

    expect(onChange).toHaveBeenCalledWith(to)
  })
})
