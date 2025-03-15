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
