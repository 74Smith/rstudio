import { expect, describe, test } from "vitest"
import { FieldWrapper } from "./field"
import { render } from "@testing-library/react"
import { userEvent } from "@testing-library/user-event"
import { StringInput } from "./string_input"

describe("Field wrapper", () => {
  test("smoke test", () => {
    render(
      <FieldWrapper name={"Test"}>
        <div />
      </FieldWrapper>
    )
  })

  test("generates id and applies to both label and input", () => {
    const output = render(
      <FieldWrapper name="Test">
        <StringInput />
      </FieldWrapper>
    )

    const label = output.container.querySelector<HTMLLabelElement>("label")
    const input = output.container.querySelector<HTMLInputElement>("input")

    expect(label?.htmlFor).toBe(input?.id)
  })

  test("field responds to changes", async () => {
    let changedValue = ""
    const output = render(
      <FieldWrapper name="Test">
        <StringInput
          onChange={(e) => {
            changedValue = e
          }}
        />
      </FieldWrapper>
    )

    const input = output.container.querySelector<HTMLInputElement>("input")
    if (!input) {
      throw new Error("Input not found")
    }

    const value = "This is a test value"
    await userEvent.type(input, value)

    expect(input.value).toBe(value)
    expect(changedValue).toBe(value)
  })
})
