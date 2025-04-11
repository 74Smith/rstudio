import { ConfigEditor } from "@/config_workarea/editor"
import { Config, ConfigSchema, FieldSchema, FieldSchemaValue, SectionSchema } from "@/lib/api"
import { buildField, buildSection, DraftConfig, DraftField, DraftSection, mapSection } from "@/lib/utils"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { useState } from "react"
import { BrowserRouter } from "react-router"
import { expect, Mock, test, vitest } from "vitest"

test("EditorPage filters", () => {
  const HELLO_SCHEMA: FieldSchema = {
    name: "hello-world",
    type: "string",
    default: "hello, world!",
    description: "Des"
  }
  const GOODBYE_SCHEMA: FieldSchema = {
    name: "goodbye-world",
    type: "string",
    default: "Goodbye, world!",
    description: "Common test"
  }

  const PING_SCHEMA: FieldSchema = {
    name: "ping",
    type: "string",
    default: "pong",
    description: "A game"
  }

  const FOO_SECTION: SectionSchema = {
    name: "Foo Section",
    key: "foo",
    fields: [HELLO_SCHEMA, GOODBYE_SCHEMA]
  }

  const BAR_SECTION: SectionSchema = {
    name: "Bar Section",
    key: "bar",
    fields: [PING_SCHEMA]
  }

  const schema: ConfigSchema = {
    name: "Test Schema",
    key: "workbench",
    sections: [FOO_SECTION, BAR_SECTION]
  }

  const config: DraftConfig = buildSection({
    key: "workbench",
    schema,
    sections: [
      buildSection({
        key: "foo",
        schema: FOO_SECTION,
        fields: [
          buildField({ key: "hello-world", schema: HELLO_SCHEMA, value: "baz", version: "buz" }),
          buildField({ key: "goodbye-world", schema: GOODBYE_SCHEMA, value: "1", version: "2" })
        ]
      }),
      buildSection({
        key: "bar",
        schema: BAR_SECTION,
        fields: [buildField({ key: "ping", schema: PING_SCHEMA, value: "pong", version: "1234" })]
      })
    ]
  })
  const onChange = () => void 0

  const { rerender, getByLabelText } = render(
    <ConfigEditor config={config} schema={schema} filter={["workbench", "foo"]} onChange={onChange} />,
    { wrapper: BrowserRouter }
  )

  // There should be an input for each field
  const helloWorld = getByLabelText("hello-world")
  expect(helloWorld).not.toBeUndefined()
  expect(helloWorld.getAttribute("value")).toEqual("baz")

  const goodbyeWorld = getByLabelText("goodbye-world")
  expect(goodbyeWorld).not.toBeUndefined()
  expect(goodbyeWorld.getAttribute("value")).toEqual("1")

  // Using a different filter
  rerender(<ConfigEditor config={config} schema={schema} filter={["workbench", "bar"]} onChange={onChange} />)

  // There should be an input for each field
  const ping = getByLabelText("ping")
  expect(ping).toBeDefined()
  expect(ping.getAttribute("value")).toEqual("pong")
})

// Create a matcher that looks a DraftConfig with a specific field value.
const configWithValue = (field: Partial<DraftField>) => {
  // eslint-disable-next-line @typescript-eslint/no-unsafe-return
  return expect.objectContaining({
    sections: expect.arrayContaining([
      expect.objectContaining({
        fields: expect.arrayContaining([expect.objectContaining(field)]) as DraftField[]
      })
    ]) as DraftSection[]
  })
}

const mockDraft = (fieldSchema: FieldSchema, value: FieldSchemaValue) => {
  // Construct a minimal Schema and Config
  const schema: ConfigSchema = {
    name: "Root Schema",
    key: "root",
    sections: [
      {
        name: "Foo Section",
        key: "foo",
        fields: [fieldSchema]
      }
    ]
  }

  const config: Config = {
    key: "root",
    sections: [
      {
        key: "foo",
        fields: [
          buildField({
            key: fieldSchema.name,
            schema: fieldSchema,
            value,
            version: "abcd"
          })
        ]
      }
    ]
  }

  // Construct the initial DraftConfig from the above config
  return mapSection(config, schema)
}

// Component to manage the state of the editor for testing purposes
const WrapperEditor = ({
  initialConfig,
  schema,
  onChangeSpy
}: {
  initialConfig: DraftConfig
  schema: ConfigSchema
  onChangeSpy: (DraftConfig: DraftConfig) => void // for testing purposes
}) => {
  const [config, setConfig] = useState<DraftConfig>(initialConfig)
  const onChange = (updatedConfig: DraftConfig) => {
    onChangeSpy(updatedConfig) // for testing purposes
    setConfig(updatedConfig)
  }
  return <ConfigEditor config={config} schema={schema} filter={[schema.key]} onChange={onChange} />
}

test.each<{
  fieldSchema: FieldSchema
  value: FieldSchemaValue
  inputValue: string
  mutations: { type: string; value: FieldSchemaValue; inputValue: string }[]
}>([
  {
    fieldSchema: {
      name: "hello-world",
      type: "string",
      default: "Hello, world!",
      description: "Description for field"
    },
    value: "",
    inputValue: "",
    mutations: [{ type: "Goodbye, World!", value: "Goodbye, World!", inputValue: "Goodbye, World!" }]
  },
  {
    fieldSchema: {
      name: "hello-world",
      type: "int",
      default: 0,
      description: "Description for field"
    },
    value: 1,
    inputValue: "1",
    mutations: [{ type: "42", value: 42, inputValue: "42" }]
  },
  {
    fieldSchema: {
      name: "hello-world",
      type: "float",
      default: 0,
      description: "Description for field"
    },
    value: 2.1,
    inputValue: "2.1",
    mutations: [{ type: "42.1", value: 42.1, inputValue: "42.1" }]
  }
])("string, int, and float types", async ({ fieldSchema, value, inputValue, mutations }) => {
  const draft = mockDraft(fieldSchema, value)
  // onChange spy to track calls to the onChange function
  const onChange = vitest.fn()

  // Render the editor with the initial config
  const { getByLabelText, container } = render(
    <WrapperEditor initialConfig={draft} schema={draft.schema} onChangeSpy={onChange} />,
    { wrapper: BrowserRouter }
  )

  // Get InputComponent
  const input = getByLabelText(fieldSchema.name)
  expect(input).toBeDefined()

  // Ensure the input has the correct value
  expect(input.getAttribute("value")).toEqual(inputValue)

  // Type into it
  for (const mutation of mutations) {
    await userEvent.clear(input)
    await userEvent.type(input, mutation.type)

    // Check onChange and value are correct
    expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: mutation.value, dirty: true }))
    expect(input.getAttribute("value")).toEqual(mutation.inputValue)
  }

  // Click the clear button to reset the input
  const clearButton = container.querySelector("[aria-label='Clear field']")
  if (!clearButton) {
    throw new Error("Clear button not found")
  }
  await userEvent.click(clearButton)

  // Check onChange and value are correct
  expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: null, dirty: true, remove: true }))
  expect(input.getAttribute("value")).toEqual("")

  // Click the undo button to reset the input back to its original value
  const undoButton = container.querySelector("[aria-label='Reset changes']")
  if (!undoButton) {
    throw new Error("Undo button not found")
  }
  await userEvent.click(undoButton)

  // Check onChange and value are correct
  expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value, dirty: false }))
  expect(input.getAttribute("value")).toEqual(inputValue)
})

test.each<{
  fieldSchema: FieldSchema
  value: FieldSchemaValue
  inputValue: string
}>([
  {
    fieldSchema: {
      name: "hello-world",
      type: "boolean",
      default: null,
      description: "Description for field"
    },
    value: null,
    inputValue: "unset"
  }
])("boolean types", async ({ fieldSchema, value, inputValue }) => {
  const draft = mockDraft(fieldSchema, value)

  // onChange spy to track calls to the onChange function
  const onChange = vitest.fn()

  // Render the editor with the initial config
  const { getByLabelText, container } = render(
    <WrapperEditor initialConfig={draft} schema={draft.schema} onChangeSpy={onChange} />,
    { wrapper: BrowserRouter }
  )

  // Get InputComponent
  const input = getByLabelText(fieldSchema.name)
  expect(input).toBeDefined()

  // Ensure the input has the correct value
  expect(input.getAttribute("data-state")).toEqual(inputValue)

  // Type into it
  await userEvent.click(input)
  expect(input.getAttribute("data-state")).toEqual("checked")

  await userEvent.click(input)
  expect(input.getAttribute("data-state")).toEqual("unchecked")

  // Click the clear button to reset the input
  const clearButton = container.querySelector("[aria-label='Clear field']")
  if (!clearButton) {
    throw new Error("Clear button not found")
  }
  await userEvent.click(clearButton)

  // Check onChange and value are correct
  expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: null, dirty: true, remove: true }))
  expect(input.getAttribute("data-state")).toEqual("unset")

  // Click the undo button to reset the input back to its original value
  const undoButton = container.querySelector("[aria-label='Reset changes']")
  if (!undoButton) {
    throw new Error("Undo button not found")
  }
  await userEvent.click(undoButton)

  // Check onChange and value are correct
  expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value, dirty: false }))
  expect(input.getAttribute("data-state")).toEqual(inputValue)
})

test.each<{
  fieldSchema: FieldSchema
  value: string[] | null
}>([
  {
    fieldSchema: {
      name: "hello-world",
      type: "string-list",
      default: null,
      description: "Description for field"
    },
    value: ["foo"]
  }
])("string-list types", async ({ fieldSchema, value }) => {
  const draft = mockDraft(fieldSchema, value)

  // onChange spy to track calls to the onChange function
  const onChange = vitest.fn()

  // Render the editor with the initial config
  const { container } = render(<WrapperEditor initialConfig={draft} schema={draft.schema} onChangeSpy={onChange} />, {
    wrapper: BrowserRouter
  })

  const addButton = container.querySelector("[aria-label='Add item']")
  if (!addButton) {
    throw new Error("Add button not found")
  }

  // Initial setup
  {
    const [input1] = container.querySelectorAll("input")
    expect(input1).toBeDefined()

    // Ensure the input has the correct value
    expect(input1.getAttribute("value")).toEqual("foo")
  }

  // Update the first string
  {
    const [input1] = container.querySelectorAll("input")

    // Type into it
    await userEvent.clear(input1) // Clear the input first to start fresh
    await userEvent.type(input1, "first item") // Type first item

    // Check onChange and value are correct
    expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: ["first item"], dirty: true }))
    expect(input1.getAttribute("value")).toEqual("first item")
  }

  // Add a second item
  {
    await userEvent.click(addButton)
    const [input1, input2] = container.querySelectorAll("input")
    await userEvent.type(input2, "second item")

    expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: ["first item", "second item"], dirty: true }))
    expect(input1.getAttribute("value")).toEqual("first item")
    expect(input2.getAttribute("value")).toEqual("second item")
  }

  // Add a third item
  {
    await userEvent.click(addButton)
    const [input1, input2, input3] = container.querySelectorAll("input")
    await userEvent.type(input3, "third item")

    expect(onChange).toHaveBeenLastCalledWith(
      configWithValue({ value: ["first item", "second item", "third item"], dirty: true })
    )
    expect(input1.getAttribute("value")).toEqual("first item")
    expect(input2.getAttribute("value")).toEqual("second item")
    expect(input3.getAttribute("value")).toEqual("third item")
  }

  // Remove the second item
  {
    // Click the remove button to reset the input
    const removeButton = container.querySelector("[aria-label='Remove item 2']")
    if (!removeButton) {
      throw new Error("Remove button not found")
    }

    await userEvent.click(removeButton)
    const [input1, input2] = container.querySelectorAll("input")

    expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: ["first item", "third item"], dirty: true }))
    expect(input1.getAttribute("value")).toEqual("first item")
    expect(input2.getAttribute("value")).toEqual("third item")
  }

  // Update the second item again (which is now the third input)
  {
    const [input1, input2] = container.querySelectorAll("input")
    await userEvent.clear(input2)
    await userEvent.type(input2, "second item")

    expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: ["first item", "second item"], dirty: true }))
    expect(input1.getAttribute("value")).toEqual("first item")
    expect(input2.getAttribute("value")).toEqual("second item")
  }

  // Click the clear button to reset the input
  {
    const clearButton = container.querySelector("[aria-label='Clear field']")
    if (!clearButton) {
      throw new Error("Clear button not found")
    }
    await userEvent.click(clearButton)
    expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value: null, dirty: true, remove: true }))
  }

  // Click the undo button to reset the input back to its original value
  {
    const undoButton = container.querySelector("[aria-label='Reset changes']")
    if (!undoButton) {
      throw new Error("Undo button not found")
    }
    await userEvent.click(undoButton)

    // Check onChange and value are correct
    expect(onChange).toHaveBeenLastCalledWith(configWithValue({ value, dirty: false }))
    const [input1] = container.querySelectorAll("input")
    expect(input1.getAttribute("value")).toEqual(value?.[0])
  }
})

test.each<{
  fieldSchema: FieldSchema
  value: string[] | null
}>([
  {
    fieldSchema: {
      name: "hello-world",
      type: "string-list",
      default: null,
      description: "Description for field"
    },
    value: ["foo"]
  }
])("multiValue sections", async ({ fieldSchema, value }) => {
  // Construct a minimal Schema and Config
  const schema: ConfigSchema = {
    name: "Root Schema",
    key: "root",
    sections: [
      {
        name: "Foo Section",
        key: "foo",
        sections: [
          {
            name: "Multivalued Section",
            key: "",
            multiValued: true,
            fields: [fieldSchema]
          }
        ]
      }
    ]
  }

  const config: Config = {
    key: "root",
    sections: [
      {
        key: "foo",
        sections: [
          {
            key: "custom-key-1234",
            fields: [
              buildField({
                key: fieldSchema.name,
                schema: fieldSchema,
                value,
                version: "abcd"
              })
            ]
          }
        ]
      }
    ]
  }

  // Construct the initial DraftConfig from the above config
  const draft = mapSection(config, schema)

  // onChange spy to track calls to the onChange function
  const onChange: Mock<(config: DraftConfig) => void> = vitest.fn()

  // Render the editor with the initial config
  const { getByText, container } = render(
    <WrapperEditor initialConfig={draft} schema={draft.schema} onChangeSpy={onChange} />,
    { wrapper: BrowserRouter }
  )

  const addButton = getByText("Add New Multivalued Section")
  expect(addButton).toBeDefined()

  const removeButton = container.querySelector("[aria-label='Clear field']")
  if (!removeButton) {
    throw new Error("Remove button not found")
  }

  const undoButton = container.querySelector("[aria-label='Reset changes']")
  if (!undoButton) {
    throw new Error("Undo button not found")
  }

  // Initial setup
  {
    const [sectionNameInput, fieldInput] = container.querySelectorAll("input")
    expect(sectionNameInput).toBeDefined()
    expect(fieldInput).toBeDefined()

    // Ensure the input has the correct value
    expect(sectionNameInput.getAttribute("value")).toEqual("custom-key-1234") // Section Name
    expect(fieldInput.getAttribute("value")).toEqual("foo") // Field value
  }

  // Renaming the section
  {
    const [sectionNameInput] = container.querySelectorAll("input")

    await userEvent.clear(sectionNameInput)
    await userEvent.type(sectionNameInput, "new-section-key") // Change section key
    expect(onChange).toHaveBeenLastCalledWith(
      expect.objectContaining({
        sections: expect.arrayContaining([
          expect.objectContaining({
            sections: expect.arrayContaining([
              expect.objectContaining({
                key: "custom-key-1234",
                rename: "new-section-key", // Renaming the section
                dirty: true, // Now it is dirty
                fields: expect.arrayContaining([
                  expect.objectContaining({ value: ["foo"] }) // Field value should remain unchanged
                ]) as DraftField[]
              })
            ]) as DraftSection[]
          })
        ]) as DraftSection[]
      })
    )
  }

  // Undo
  {
    const [sectionNameInput, fieldInput] = container.querySelectorAll("input")

    // Assert that the rename key starts as "new-section-key"
    let lastCall = onChange.mock.calls[onChange.mock.calls.length - 1]
    expect(lastCall[0].sections?.[0].sections?.[0].rename).toBe("new-section-key")

    await userEvent.click(undoButton)

    expect(onChange).toHaveBeenLastCalledWith(
      expect.objectContaining({
        sections: expect.arrayContaining([
          expect.objectContaining({
            sections: expect.arrayContaining([
              expect.objectContaining({
                key: "custom-key-1234",
                dirty: false,
                fields: expect.arrayContaining([
                  expect.objectContaining({
                    value: ["foo"] // Field value should remain unchanged
                  })
                ]) as DraftField[]
              })
            ]) as DraftSection[]
          })
        ]) as DraftSection[]
      })
    )

    // Assert that the rename key reverts to undefined
    // We cannot use the `expect.objectContaining()` matcher because the key does not exist.
    lastCall = onChange.mock.calls[onChange.mock.calls.length - 1]
    expect(lastCall[0].sections?.[0].sections?.[0].rename).toBeUndefined()

    expect(sectionNameInput.getAttribute("value")).toEqual("custom-key-1234") // Section Name
    expect(fieldInput.getAttribute("value")).toEqual("foo") // Field value
  }

  // Remove
  {
    const [sectionNameInput, fieldInput] = container.querySelectorAll("input")
    expect(sectionNameInput).toBeDefined()
    expect(sectionNameInput.getAttribute("value")).toEqual("custom-key-1234")
    expect(fieldInput.getAttribute("value")).toEqual("foo")
    expect(fieldInput).toBeDefined()

    await userEvent.click(removeButton)

    expect(onChange).toHaveBeenLastCalledWith(
      expect.objectContaining({
        sections: expect.arrayContaining([
          expect.objectContaining({
            sections: expect.arrayContaining([
              expect.objectContaining({
                key: "custom-key-1234",
                sections: []
              })
            ]) as DraftSection[]
          })
        ]) as DraftSection[]
      })
    )

    // The section should now be removed
    expect(container.querySelectorAll("input").length).toEqual(0)
  }
})

test.each<{
  fieldSchema: FieldSchema
  value: string[] | null
}>([
  {
    fieldSchema: {
      name: "hello-world",
      type: "string-list",
      default: null,
      description: "Description for field"
    },
    value: ["foo"]
  }
])("normal sections", async ({ fieldSchema, value }) => {
  // Construct a minimal Schema and Config
  const schema: ConfigSchema = {
    name: "Root Schema",
    key: "root",
    sections: [
      {
        name: "Foo Section",
        key: "foo",
        fields: [fieldSchema]
      }
    ]
  }

  const config: Config = {
    key: "root",
    sections: [
      {
        key: "foo",
        fields: [
          buildField({
            key: fieldSchema.name,
            schema: fieldSchema,
            value,
            version: "abcd"
          })
        ]
      }
    ]
  }

  // Construct the initial DraftConfig from the above config
  const draft = mapSection(config, schema)

  // onChange spy to track calls to the onChange function
  const onChange = vitest.fn()

  // Render the editor with the initial config
  const { container } = render(<WrapperEditor initialConfig={draft} schema={draft.schema} onChangeSpy={onChange} />, {
    wrapper: BrowserRouter
  })

  const removeButton = container.querySelector("[aria-label='Clear field']")
  if (!removeButton) {
    throw new Error("Remove button not found")
  }

  const undoButton = container.querySelector("[aria-label='Reset changes']")
  if (!undoButton) {
    throw new Error("Undo button not found")
  }

  // Initial setup
  {
    const [fieldInput] = container.querySelectorAll("input")
    expect(fieldInput).toBeDefined()

    // Ensure the input has the correct value
    expect(fieldInput.getAttribute("value")).toEqual("foo") // Field value
  }

  // Undo
  {
    const [fieldInput] = container.querySelectorAll("input")
    await userEvent.click(undoButton)

    expect(onChange).toHaveBeenLastCalledWith(
      expect.objectContaining({
        sections: expect.arrayContaining([
          expect.objectContaining({
            fields: expect.arrayContaining([
              expect.objectContaining({ value: ["foo"] }) // Field value should remain unchanged
            ]) as DraftField[]
          })
        ]) as DraftSection[]
      })
    )
    expect(fieldInput.getAttribute("value")).toEqual("foo") // Field value
  }

  // Remove
  {
    const [fieldInput] = container.querySelectorAll("input")
    await userEvent.click(removeButton)

    expect(onChange).toHaveBeenLastCalledWith(
      expect.objectContaining({
        sections: expect.arrayContaining([
          expect.objectContaining({
            fields: expect.arrayContaining([
              expect.objectContaining({ value: null, remove: true }) // Field value should be null
            ]) as DraftField[]
          })
        ]) as DraftSection[]
      })
    )
    expect(fieldInput.getAttribute("value")).toEqual("")
  }
})
