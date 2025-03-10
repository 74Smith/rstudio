import { test, describe, expect, vitest } from "vitest"
import { render } from "@testing-library/react"
import { SchemaInfo, fieldValueToString } from "./schema_info"
import userEvent from "@testing-library/user-event"
import { FieldSchemaType, FieldSchemaValue } from "@/lib/api"

describe("schema info on set to default with non-empty defaults", () => {
  test.each<{ type: FieldSchemaType; value: FieldSchemaValue }>([
    { type: "string", value: "test" },
    { type: "boolean", value: false },
    { type: "int", value: 1 },
    { type: "float", value: 1.0 },
    { type: "string-list", value: ["val1", "val2"] },
    { type: "string", value: "" },
    { type: "boolean", value: undefined },
    { type: "int", value: null },
    { type: "string-list", value: [] }
  ])("type: $type, value: $value", async ({ type, value }) => {
    const onSetToDefault = vitest.fn()
    const output = render(
      <SchemaInfo
        schema={{
          type,
          default: value,
          name: type,
          description: "description"
        }}
        onSetToDefault={onSetToDefault}
      />
    )

    const popoverTrigger = output.container.querySelector<HTMLButtonElement>(`[data-slot="popover-trigger"]`)
    if (!popoverTrigger) throw new Error("popover trigger not found")

    await userEvent.click(popoverTrigger)

    const button = output.getByTitle("Set field value to default")

    await userEvent.click(button)

    expect(onSetToDefault).toHaveBeenCalledWith(value)
  })
})

describe("descriptive printing function outputs", () => {
  test("undefined value", () => {
    expect(fieldValueToString("string", undefined)).toBe("Unset")
  })
  test("null value", () => {
    expect(fieldValueToString("string", null)).toBe("Unset")
  })
  test("empty string value", () => {
    expect(fieldValueToString("string", "")).toBe("Unset")
  })
  test("non-empty string value", () => {
    expect(fieldValueToString("string", "test")).toBe("test")
  })
  test("empty string-list (array) value", () => {
    expect(fieldValueToString("string-list", [])).toBe("Unset")
  })
  test("non-empty string-list (array) value", () => {
    expect(fieldValueToString("string-list", ["a", "b"])).toBe(["a", "b"].join(", "))
  })
  test("boolean value - Off (false)", () => {
    expect(fieldValueToString("boolean", false)).toBe("Off")
  })
  test("boolean value - On (true)", () => {
    expect(fieldValueToString("boolean", true)).toBe("On")
  })
  test("float value, includes decimal", () => {
    expect(fieldValueToString("float", 1)).toBe("1.0")
  })
  test(`float value, zero shouldn't be "Unset"`, () => {
    expect(fieldValueToString("float", 0)).toBe("0.0")
  })
  test("int value, truncates decimal", () => {
    expect(fieldValueToString("int", 2.5)).toBe("2")
  })
  test(`int value, zero shouldn't be "Unset"`, () => {
    expect(fieldValueToString("int", 0)).toBe("0")
  })
})
