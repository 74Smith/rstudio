import { expect, test, describe } from "vitest"
import { Config, ConfigSchema, FieldSchema, Section, SectionSchema } from "./api"
import { MOCK_SCHEMA, MOCK_VALUES } from "./mocks"
import {
  buildField,
  buildSection,
  cn,
  DraftConfig,
  DraftField,
  DraftNode,
  DraftSection,
  fieldValueToString,
  findDraft,
  findSchemaNode,
  mapDraftConfigToRequestBody,
  mapSection,
  traverse
} from "./utils"

test("cn() takes an array of strings", () => {
  expect(cn(["foo", "bar"])).toBe("foo bar")
})

test("cn() takes a simple string", () => {
  expect(cn("foo bar")).toBe("foo bar")
})

test("cn() takes a simple string with extra whitespace", () => {
  expect(cn("foo       bar")).toBe("foo bar")
})

test("mapSection() with a simple Section", () => {
  const schema: SectionSchema = {
    key: "root",
    name: "Root Config",
    fields: [{ type: "string", default: "", description: "Foo String", name: "foo" }]
  }
  const section: Section = {
    root: { foo: { value: "bar", version: "baz" } }
  }
  expect(mapSection(section, schema)).toMatchObject({
    cid: expect.any(String) as string,
    key: "root",
    type: "section",
    value: [
      {
        cid: expect.any(String) as string,
        type: "field",
        value: "bar",
        version: "baz"
      }
    ]
  })
})

test("mapSection() with a section in a section", () => {
  const schema: SectionSchema = {
    key: "root",
    name: "Root Config",
    sections: [
      {
        key: "foo",
        name: "Foo Section",
        fields: [{ name: "bar", type: "string", default: "", description: "Foo String" }]
      }
    ]
  }
  const section: Section = {
    root: { foo: { bar: { value: "baz", version: "buz" } } }
  }

  expect(mapSection(section, schema)).toMatchObject({
    cid: expect.any(String) as string,
    key: "root",
    type: "section",
    value: [
      {
        cid: expect.any(String) as string,
        type: "section",
        key: "foo",
        value: [
          {
            cid: expect.any(String) as string,
            type: "field",
            value: "baz",
            version: "buz"
          }
        ]
      }
    ]
  })
})

test("mapSection() with a multivalued section in a section", () => {
  const schema: SectionSchema = {
    key: "root",
    name: "Root Config",
    sections: [
      {
        key: "profiles",
        name: "Profiles Section",
        sections: [
          {
            key: "",
            name: "Profile",
            multiValued: true,
            fields: [{ type: "string", default: "", description: "Foo String", name: "bar" }]
          }
        ]
      }
    ]
  }
  const section: Section = {
    root: {
      profiles: {
        example1: { bar: { value: "bar", version: "baz" } },
        example2: { bar: { value: "bar", version: "baz" } }
      }
    }
  }

  expect(mapSection(section, schema)).toMatchObject({
    cid: expect.any(String) as string,
    type: "section",
    key: "root",
    value: [
      {
        cid: expect.any(String) as string,
        key: "profiles",
        schema: expect.anything(),
        type: "section",
        value: [
          {
            cid: expect.any(String) as string,
            schema: expect.anything(),
            type: "section",
            key: "example1",
            value: [
              {
                cid: expect.any(String) as string,
                schema: expect.anything(),
                type: "field",
                value: "bar",
                version: "baz"
              }
            ]
          },
          {
            cid: expect.any(String) as string,
            schema: expect.anything(),
            type: "section",
            key: "example2",
            value: [
              {
                cid: expect.any(String) as string,
                schema: expect.anything(),
                type: "field",
                value: "bar",
                version: "baz"
              }
            ]
          }
        ]
      }
    ]
  })
})

test("mapSection() with a complex Config", () => {
  const config: Config = {
    workbench: {
      foo: {
        value: "foobar",
        version: "0x1234"
      },
      bar: {
        value: "bazbuz",
        version: "0x1234"
      },
      profiles: {
        "@posit-super-user": {
          cpus: { value: 5, version: "0x1234" },
          mem: { value: 1024, version: "0x1234" }
        }
      }
    }
  }

  // const pongSchema: FieldSchema = {
  //   name: "pong",
  //   description: "Ying to my yang",
  //   type: "int",
  //   default: 0
  // }
  // const pingSchema: SectionSchema = {
  //   name: "Ping Schema",
  //   key: "ping",
  //   fields: [pongSchema]
  // }

  const cpusSchema: FieldSchema = { name: "cpus", description: "Number of cpus", type: "float", default: 0 }
  const memSchema: FieldSchema = { name: "mem", description: "Amount of memory", type: "float", default: 0 }

  const profileSchema: SectionSchema = {
    name: "Profile Schema",
    key: "",
    multiValued: true,
    fields: [cpusSchema, memSchema]
  }

  const profilesSchema: SectionSchema = {
    name: "Profiles Section",
    key: "profiles",
    sections: [profileSchema]
  }

  const fooSchema: FieldSchema = { name: "foo", description: "Foo Description", type: "float", default: 0 }
  const barSchema: FieldSchema = { name: "bar", description: "Bar Description", type: "float", default: 0 }

  const schema: SectionSchema = {
    name: "Workbench Configuration",
    key: "workbench",
    fields: [fooSchema, barSchema],
    sections: [profilesSchema]
  }

  expect(mapSection(config, schema)).toMatchObject({
    cid: expect.any(String) as string,
    type: "section",
    key: "workbench",
    schema: schema,
    value: [
      {
        schema: fooSchema,
        cid: expect.any(String) as string,
        type: "field",
        key: "foo",
        value: "foobar",
        version: "0x1234"
      },
      {
        schema: barSchema,
        cid: expect.any(String) as string,
        type: "field",
        key: "bar",
        value: "bazbuz",
        version: "0x1234"
      },
      {
        schema: profilesSchema,
        cid: expect.any(String) as string,
        type: "section",
        key: "profiles",
        value: [
          {
            schema: profileSchema,
            cid: expect.any(String) as string,
            type: "section",
            key: "@posit-super-user",
            value: [
              {
                schema: cpusSchema,
                cid: expect.any(String) as string,
                type: "field",
                key: "cpus",
                value: 5,
                version: "0x1234"
              },
              {
                schema: memSchema,
                cid: expect.any(String) as string,
                type: "field",
                key: "mem",
                value: 1024,
                version: "0x1234"
              }
            ]
          }
        ]
      }
    ]
  })
})

describe("findDraft tests", () => {
  test("findDraft with no filter returns undefined", () => {
    const config: DraftField = { type: "field", key: "foo", value: "1", version: "b" }

    expect(findDraft(config, [])).toBeUndefined()
  })

  test("findDraft with 1 field", () => {
    const config: DraftField = { type: "field", key: "foo", value: "1", version: "b" }

    // Find a non-existant field
    expect(findDraft(config, ["not a real key"])).toBeUndefined()

    // Can find the field
    expect(findDraft(config, ["foo"])).toEqual({ type: "field", key: "foo", value: "1", version: "b" })
  })

  test("findDraft with 1 section", () => {
    const config: DraftSection = {
      type: "section",
      key: "bar",
      value: [{ type: "field", key: "foo", value: "1", version: "b" }]
    }

    // Find a non-existant field
    expect(findDraft(config, ["not a real key!!"])).toBeUndefined()

    // Find the section
    expect(findDraft(config, ["bar"])).toEqual(config)

    // Find the field
    expect(findDraft(config, ["bar", "foo"])).toEqual(config.value[0])
  })

  test("findDraft with a DraftConfig with 1 section with 2 fields", () => {
    const foo: DraftField = { type: "field", key: "foo", value: "1", version: "a" }
    const bar: DraftField = { type: "field", key: "bar", value: "2", version: "b" }
    const config: DraftConfig = {
      type: "section",
      key: "general",
      value: [foo, bar]
    }

    // Find a non-existent field
    expect(findDraft(config, ["not a real key"])).toBeUndefined()

    // Find the section
    expect(findDraft(config, ["general"])).toEqual(config)

    // Find general.foo
    expect(findDraft(config, ["general", "foo"])).toEqual(foo)

    // Find general.bar
    expect(findDraft(config, ["general", "bar"])).toEqual(bar)
  })

  test("findDraft with a nested section", () => {
    const foo: DraftField = { type: "field", key: "foo", value: "1", version: "a" }
    const bar: DraftField = { type: "field", key: "bar", value: "2", version: "b" }
    const focus: DraftSection = { type: "section", key: "focus", value: [foo, bar] }
    const general: DraftSection = {
      type: "section",
      key: "general",
      value: [focus]
    }
    const config: DraftConfig = general

    // Find a non-existent field
    expect(findDraft(config, ["not a real key"])).toBeUndefined()

    // Find each item
    expect(findDraft(config, ["general"])).toEqual(general)
    expect(findDraft(config, ["general", "focus"])).toEqual(focus)
    expect(findDraft(config, ["general", "focus", "foo"])).toEqual(foo)
    expect(findDraft(config, ["general", "focus", "bar"])).toEqual(bar)
  })
})

test("findSchema can find a schema given its path", () => {
  const BAR_SCHEMA: FieldSchema = {
    name: "name",
    type: "string",
    default: 0,
    description: "Des"
  }

  const FOO_SCHEMA: SectionSchema = {
    name: "Foo",
    key: "foo",
    fields: [BAR_SCHEMA]
  }

  const schema: ConfigSchema = {
    name: "Test Schema",
    key: "test",
    sections: [FOO_SCHEMA]
  }

  expect(findSchemaNode(schema, ["test", "foo"])).toEqual(FOO_SCHEMA)
})

test("findSchemaNode using the mock schema", () => {
  const schema = MOCK_SCHEMA

  const s = findSchemaNode(schema, ["workbench", "distributedWorkloads"])

  expect(s).toEqual(MOCK_SCHEMA.sections[1])

  expect(findSchemaNode(schema, ["workbench", "distributedWorkloads", "local", "resourceLimits"])).toEqual(
    MOCK_SCHEMA.sections[1].sections[0].sections[0]
  )

  expect(
    findSchemaNode(schema, [
      "workbench",
      "distributedWorkloads",
      "local",
      "resourceLimits",
      "", // notice the empty key for multi-valued section
      "allow-custom-resources"
    ])
  ).toEqual(MOCK_SCHEMA.sections[1].sections[0].sections[0].sections[0].fields[0])
})

describe.skip("map draft config to request body", () => {
  test("mapDraftConfigToRequestBody with a Config", () => {
    const dirtyKeys = [["foo", "bar"]]
    const nodes: DraftConfig = {
      type: "section",
      key: "foo",
      value: [
        { type: "field", key: "bar", value: "bar", version: "1234" },
        {
          type: "section",
          key: "ping",
          value: [
            { type: "field", key: "bar", value: "bar", version: "1234" },
            { type: "field", key: "titleist", value: "ping", version: "1234" }
          ]
        }
      ]
    }

    const config = mapDraftConfigToRequestBody(nodes, dirtyKeys)

    expect(config).toEqual({
      foo: {
        bar: {
          value: "bar",
          version: "1234"
        }
      }
    })
  })

  test("mapDraftConfigToRequestBody", () => {
    const dirtyKeys = [
      ["foo", "bar"],
      ["foo", "baz"],
      ["foo", "buz"],
      ["foo", "ping", "pong"]
    ]
    const config: Config = {
      foo: {
        bar: {
          // Field with a value
          value: "baz",
          version: "1234"
        },
        baz: {
          // New field (no version)
          value: "baz",
          version: null
        },
        buz: {
          // Deleting a field (version present, no value)
          value: null,
          version: "1234"
        },
        ping: {
          pong: {
            // TODO: new field with no value. Should this be stripped?
            value: null,
            version: null
          }
        }
      }
    }

    expect(mapDraftConfigToRequestBody(mapConfig(config), dirtyKeys)).toEqual({
      foo: {
        bar: {
          // Field with a value
          value: "baz",
          version: "1234"
        },
        baz: {
          // New field (no version)
          value: "baz",
          version: null
        },
        buz: {
          // Deleting a field (version present, no value)
          value: null,
          version: "1234"
        }
      }
    })
  })

  test("mapDraftConfigToRequestBody with no nodes", () => {
    expect(mapDraftConfigToRequestBody([], [])).toEqual({})
  })

  test("mapDraftConfigToRequestBody round-trip", () => {
    // Config -> DraftConfig -> Config
    const config = MOCK_VALUES // Config
    const draft = mapConfig(config) // DraftConfig
    const end = mapDraftConfigToRequestBody(draft, []) // Config
    expect(end).toEqual({})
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

test("traverse can find all dirty nodes", () => {
  const bar = buildField({ key: "bar", value: 42, version: null, dirty: true })
  const baz = buildField({ key: "baz", value: 42, version: null, dirty: false })
  const buz = buildField({ key: "buz", value: 42, version: null, dirty: true })
  const nestedBar = buildField({ key: "nested-bar", value: 42, version: null, dirty: true })
  const nestedBaz = buildField({ key: "nested-baz", value: 42, version: null, dirty: false })
  const nestedBuz = buildField({ key: "nested-buz", value: 42, version: null, dirty: true })
  const nestedSection = buildSection({ key: "nested-section", dirty: true, value: [nestedBar, nestedBaz, nestedBuz] })
  const config: DraftSection = buildSection({
    key: "foo",
    value: [bar, baz, buz, nestedSection]
  })
  const result = traverse(config, (node: DraftNode) => {
    return Boolean(node.dirty)
  })

  expect(result).toEqual([bar, buz, nestedSection, nestedBar, nestedBuz])
})

test("traverse can find dirty schemas", () => {
  const bar = buildField({ key: "bar", value: 42, version: null, dirty: true })
  const baz = buildField({ key: "baz", value: 42, version: null, dirty: false })
  const buz = buildField({ key: "buz", value: 42, version: null, dirty: true })
  const config: DraftSection = buildSection({
    key: "foo",
    value: [bar, baz, buz]
  })

  const path = ["foo", "bar"]
  const result = traverse(config, (node: DraftNode) => {
    if (path.length === 0) return false

    const key = path.shift()
    if (node.key === key) {
      return true
    }

    return false
  })

  expect(result).toEqual([config, bar])
})
