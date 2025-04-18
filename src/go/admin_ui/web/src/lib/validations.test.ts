import { describe, expect, test } from "vitest"
import { FieldSchema, ValidationError } from "./api"
import { store } from "./store"
import { buildField, buildSection } from "./utils"
import { applyAndValidate, clearDuplicateKeyErrorsIfNone, renameSection, validators } from "./validations"

describe("float and int overflows", () => {
  test.each([parseFloat("78978978978978942293424343204323429432")])("overly large nubers are invaid", (value) => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0.0,
      type: "float",
      description: "A float",
      constraints: {
        required: true
      }
    }

    const field = buildField({ key: "foo", value: 0.0, schema })
    const newField = applyAndValidate(field, schema, value)
    expect(newField.errors).toBeDefined()
    expect(newField.errors).toMatchObject([{ level: "error", message: "A valid number is required" }])
  })

  test.each([parseInt("78978978978978942293424343204323429432")])("overly large nubers are invaid", (value) => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0.0,
      type: "int",
      description: "An int",
      constraints: {
        required: true
      }
    }

    const field = buildField({ key: "foo", value: 0, schema })
    const newField = applyAndValidate(field, schema, value)
    expect(newField.errors).toBeDefined()
    expect(newField.errors).toMatchObject([{ level: "error", message: "A valid number is required" }])
  })
})

describe("required", () => {
  describe("with a string", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: "",
      type: "string",
      description: "A string",
      constraints: {
        required: true
      }
    }

    const field = buildField({ key: "foo", value: "", schema })

    test.each([{ value: null }, { value: "" }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: "A" }, { value: "Happy Path" }])("with valid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toEqual([])
    })
  })

  describe("with a boolean", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: false,
      type: "boolean",
      description: "A boolean",
      constraints: {
        required: true
      }
    }

    const field = buildField({ key: "foo", value: false, schema })

    test.each([{ value: null }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: true }, { value: false }])("with valid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toEqual([])
    })
  })

  describe("with an integer", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0,
      type: "int",
      description: "An int",
      constraints: {
        required: true
      }
    }

    const field = buildField({ key: "foo", value: 0, schema })

    test.each([
      { value: null },
      { value: -1.1 },
      { value: 1.1 },
      { value: Number.MAX_VALUE },
      { value: Number.MIN_VALUE }
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([
      { value: -1 },
      { value: -0 },
      { value: 0 },
      { value: 1 },
      { value: Number.MAX_SAFE_INTEGER },
      { value: Number.MIN_SAFE_INTEGER }
    ])("with valid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toEqual([])
    })
  })

  describe("with a float", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0.0,
      type: "float",
      description: "A float",
      constraints: {
        required: true
      }
    }

    const field = buildField({ key: "foo", value: 0.0, schema })

    test.each([{ value: null }, { value: Number.MAX_VALUE }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([
      { value: -1 },
      { value: -0 },
      { value: 0 },
      { value: 1 },
      { value: -1.1 },
      { value: 1.1 },
      { value: Number.MAX_SAFE_INTEGER },
      { value: Number.MIN_SAFE_INTEGER },
      { value: Number.MIN_VALUE } // The min value is okay for float, but not the max.
    ])("with valid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toEqual([])
    })
  })

  describe("with a string-list", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: [],
      type: "string-list",
      description: "A string-list",
      constraints: {
        required: true
      }
    }

    const field = buildField({ key: "foo", value: [], schema })

    test.each([{ value: null }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: [] }, { value: ["one item"] }, { value: ["one item", "two item"] }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })
})

describe("minimum", () => {
  test("are ignored with a string", () => {
    expect(validators.string?.minimum).toBeUndefined()
  })

  test("are ignored with a boolean", () => {
    expect(validators.boolean?.minimum).toBeUndefined()
  })

  test("are ignored by string-list", () => {
    expect(validators["string-list"]?.minimum).toBeUndefined()
  })

  describe("with an integer", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0,
      type: "int",
      description: "An int",
      constraints: {
        minimum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0, schema })

    test.each([{ value: -1 }, { value: Number.MIN_SAFE_INTEGER }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: -0 }, { value: 0 }, { value: 1 }, { value: Number.MAX_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })

  describe("with a float", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0.0,
      type: "float",
      description: "A float",
      constraints: {
        minimum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0.0, schema })

    test.each([{ value: -2.0 }, { value: Number.MIN_SAFE_INTEGER }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: -0 }, { value: 0 }, { value: 1 }, { value: Number.MAX_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })
})

describe("exclusiveMinimum", () => {
  test("are ignored with a string", () => {
    expect(validators.string?.exclusiveMinimum).toBeUndefined()
  })

  test("are ignored with a boolean", () => {
    expect(validators.boolean?.exclusiveMinimum).toBeUndefined()
  })

  test("are ignored by string-list", () => {
    expect(validators["string-list"]?.exclusiveMinimum).toBeUndefined()
  })

  describe("with an integer", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0,
      type: "int",
      description: "An int",
      constraints: {
        exclusiveMinimum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0, schema })

    test.each([
      { value: -0 }, // Exclusive
      { value: 0 }, // Exclusive
      { value: -1 },
      { value: Number.MIN_SAFE_INTEGER }
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: 1 }, { value: Number.MAX_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })

  describe("with a float", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0.0,
      type: "float",
      description: "A float",
      constraints: {
        exclusiveMinimum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0.0, schema })

    test.each([
      { value: -0 }, // Exclusive
      { value: 0 }, // Exclusive
      { value: -2.0 },
      { value: Number.MIN_SAFE_INTEGER }
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: 1 }, { value: Number.MAX_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })
})

describe("maximum", () => {
  test("are ignored with a string", () => {
    expect(validators.string?.maximum).toBeUndefined()
  })

  test("are ignored with a boolean", () => {
    expect(validators.boolean?.maximum).toBeUndefined()
  })

  test("are ignored by string-list", () => {
    expect(validators["string-list"]?.maximum).toBeUndefined()
  })

  describe("with an integer", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0,
      type: "int",
      description: "An int",
      constraints: {
        maximum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0, schema })

    test.each([{ value: 1 }, { value: Number.MAX_SAFE_INTEGER }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: -0 }, { value: 0 }, { value: -1 }, { value: Number.MIN_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })

  describe("with a float", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0.0,
      type: "float",
      description: "A float",
      constraints: {
        maximum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0.0, schema })

    test.each([{ value: 1 }, { value: Number.MAX_SAFE_INTEGER }])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: -0 }, { value: 0 }, { value: -2.0 }, { value: Number.MIN_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })
})

describe("exclusiveMaximum", () => {
  test("are ignored with a string", () => {
    expect(validators.string?.exclusiveMaximum).toBeUndefined()
  })

  test("are ignored with a boolean", () => {
    expect(validators.boolean?.exclusiveMaximum).toBeUndefined()
  })

  test("are ignored by string-list", () => {
    expect(validators["string-list"]?.exclusiveMaximum).toBeUndefined()
  })

  describe("with an integer", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0,
      type: "int",
      description: "An int",
      constraints: {
        exclusiveMaximum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0, schema })

    test.each([
      { value: -0 }, // Exclusive
      { value: 0 }, // Exclusive
      { value: 1 },
      { value: Number.MAX_SAFE_INTEGER }
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: -1 }, { value: Number.MIN_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })

  describe("with a float", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: 0.0,
      type: "float",
      description: "A float",
      constraints: {
        exclusiveMaximum: 0
      }
    }

    const field = buildField({ key: "foo", value: 0.0, schema })

    test.each([
      { value: -0 }, // Exclusive
      { value: 0 }, // Exclusive
      { value: 1 },
      { value: Number.MAX_SAFE_INTEGER }
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([{ value: null }, { value: -2.0 }, { value: Number.MIN_SAFE_INTEGER }])(
      "with valid value: `$value`",
      ({ value }) => {
        const newField = applyAndValidate(field, schema, value)
        expect(newField.errors).toEqual([])
      }
    )
  })
})

describe("pattern", () => {
  test("are ignored with a boolean", () => {
    expect(validators.boolean?.pattern).toBeUndefined()
  })

  test("are ignored with an int", () => {
    expect(validators.int?.pattern).toBeUndefined()
  })

  test("are ignored with a float", () => {
    expect(validators.float?.pattern).toBeUndefined()
  })

  describe("with a string-list", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: "",
      type: "string-list",
      description: "A string list",
      constraints: {
        pattern: {
          regexp: "^[a-zA-Z]+$",
          error: "letters only"
        }
      }
    }

    const field = buildField({ key: "foo", value: "", schema })

    test.each([
      { value: null },
      { value: ["Hello World"] }, // Includes a space
      { value: ["a", "b,c"] }, // Includes a comma in the second entry
      { value: ["A", "B", " "] } // Patterns are not applied to empty strings
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([
      { value: ["A", "B"] }, // 1 character
      { value: ["HappyPath"] }, // More than 1 character
      { value: ["A", "B", ""] } // Patterns are not applied to empty strings
    ])("with valid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toEqual([])
    })
  })

  describe("with a string", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: "",
      type: "string",
      description: "A string",
      constraints: {
        pattern: {
          regexp: "^[a-zA-Z]+$",
          error: "letters only"
        }
      }
    }

    const field = buildField({ key: "foo", value: "", schema })

    test.each([
      { value: "Hello World" } // Includes a space
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([
      { value: "A" },
      { value: "HappyPath" },
      { value: "" }, // Patterns are not applied to empty strings
      { value: null } // Patterns are not applied to null values
    ])("with valid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toEqual([])
    })
  })
})
describe("fromSections", () => {
  test("are ignored by string", () => {
    expect(validators.string?.fromSections).toBeUndefined()
  })

  test("are ignored with a boolean", () => {
    expect(validators.boolean?.fromSections).toBeUndefined()
  })

  test("are ignored with an int", () => {
    expect(validators.int?.fromSections).toBeUndefined()
  })

  test("are ignored with a float", () => {
    expect(validators.float?.fromSections).toBeUndefined()
  })

  describe("with a string-list", () => {
    const schema: FieldSchema = {
      name: "foo",
      default: "",
      type: "string-list",
      description: "A string-list",
      constraints: {
        fromSections: "root.foo"
      }
    }

    const field = buildField({ key: "foo", value: "", schema })

    // Setup the config:
    // root -> [foo] -> [foo, bar, baz]
    store.getState().setDraft(
      buildSection({
        key: "root",
        schema: { key: "root", name: "Root Schema" },
        sections: [
          buildSection({
            key: "foo",
            schema: {
              key: "foo",
              name: "Foo Sections"
            },
            sections: [
              buildSection({ key: "foo", schema: { key: "foo", name: "foo" } }),
              buildSection({ key: "bar", schema: { key: "bar", name: "bar" } }),
              buildSection({ key: "baz", schema: { key: "baz", name: "baz" } })
            ]
          })
        ]
      })
    )

    test.each([
      { value: ["Hello World"] } // Is not one of foo, bar, or baz
    ])("Invalid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toBeDefined()
      expect(newField.errors).toMatchObject([{ level: "error", message: expect.any(String) as string }])
    })

    test.each([
      { value: null }, // Does not make the field required
      { value: ["foo"] },
      { value: ["foo", "bar"] },
      { value: ["foo", "bar", "baz"] }
    ])("with valid value: `$value`", ({ value }) => {
      const newField = applyAndValidate(field, schema, value)
      expect(newField.errors).toEqual([])
    })

    test("is valid if the referenced section is empty", () => {
      // Setup the config:
      // root -> [foo] -> []
      store.getState().setDraft(
        buildSection({
          key: "root",
          schema: { key: "root", name: "Root Schema" },
          sections: [
            buildSection({
              key: "foo",
              schema: {
                key: "foo",
                name: "Foo Sections"
              },
              sections: []
            })
          ]
        })
      )

      const newField = applyAndValidate(field, schema, ["foo"])
      expect(newField.errors).toEqual([])
    })

    test("is valid if the referenced section does not exist", () => {
      // Setup the config:
      // root -> [foo] -> undefined
      store.getState().setDraft(
        buildSection({
          key: "root",
          schema: { key: "root", name: "Root Schema" },
          sections: [
            buildSection({
              key: "foo",
              schema: {
                key: "foo",
                name: "Foo Sections"
              }
            })
          ]
        })
      )

      const newField = applyAndValidate(field, schema, ["foo"])
      expect(newField.errors).toEqual([])
    })
  })
})

describe("renameSection()", () => {
  const section = buildSection({
    key: "foo",
    schema: { key: "foo", name: "Section", multiValued: true }
  })
  buildSection({ key: "parent", sections: [section], schema: { key: "parent", name: "Section" } })

  test.each(["*", "@posit-super-users", "jsmith"])("will not have any errors if the name is valid", (value) => {
    const newSection = renameSection(section, value)
    expect(newSection.rename).toEqual(value)
    expect(newSection.errors).toHaveLength(0)
  })

  test.each(["!", "[*]"])("will have errors if the name is invalid", (value) => {
    const newSection = renameSection(section, value)
    expect(newSection.rename).toEqual(value)
    expect(newSection.errors).toHaveLength(1)
  })

  test("will clear any known errors", () => {
    const newSection = renameSection(
      { ...section, errors: [{ type: "invalid_type", level: "error", message: "Invalid!" }] },
      "Hello"
    )

    expect(newSection.errors).toHaveLength(0)
  })

  test("will persist the dirty attribute", () => {
    const newSection = renameSection({ ...section, dirty: true }, "Hello")
    expect(newSection.dirty).toEqual(true)
  })

  test("uniqueness constraint on section names", () => {
    const foo = buildSection({
      key: "foo",
      schema: { key: "foo", name: "Section", multiValued: true }
    })
    const bar = buildSection({
      key: "bar",
      schema: { key: "bar", name: "Section", multiValued: true }
    })
    const parent = buildSection({ key: "parent", sections: [foo, bar], schema: { key: "parent", name: "Section" } })
    store.getState().setDraft(parent)

    const fooRenamed = renameSection(foo, "bar")
    expect(fooRenamed.errors).toHaveLength(1)
    expect(fooRenamed.errors).toEqual([
      { type: "duplicate_key", level: "error", message: expect.any(String) as string }
    ])
  })
})

test("clearDuplicateKeyErrorsIfNone()", () => {
  const foo = buildSection({
    key: "foo",
    schema: { key: "foo", name: "Section", multiValued: true }
  })
  const bar = buildSection({
    key: "bar",
    schema: { key: "bar", name: "Section", multiValued: true }
  })
  const errors: ValidationError[] = [
    { level: "error", type: "duplicate_key", message: "Duplicate Key" },
    { level: "error", type: "constraint", message: "Some constraint Error" }
  ]
  const parent = buildSection({
    key: "parent",
    sections: [foo, bar],
    schema: { key: "parent", name: "Section" },
    errors
  })
  store.getState().setDraft(parent)

  // Starts with 2 errors: constraint and duplicate_key
  expect(parent.errors.length).toBe(2)
  const newParent = clearDuplicateKeyErrorsIfNone(parent)

  // Ends with just 1 error: constraint. The duplicate_key error was removed
  expect(newParent.errors.length).toBe(1)
  expect(newParent.errors).toEqual([{ level: "error", type: "constraint", message: "Some constraint Error" }])
})
