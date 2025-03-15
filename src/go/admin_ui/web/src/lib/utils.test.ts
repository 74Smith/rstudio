import { expect, test, describe } from "vitest"
import { Config, ConfigSchema, FieldSchema, Section, SectionSchema } from "./api"
import { MOCK_SCHEMA, MOCK_VALUES } from "./mocks"
import {
  cn,
  DraftConfig,
  DraftField,
  DraftSection,
  fieldValueToString,
  findDraft,
  findSchemaNode,
  mapConfig,
  mapDraftConfigToRequestBody,
  mapSection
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
  const section: Section = {
    foo: { value: "bar", version: "baz" }
  }
  expect(mapSection(section)).toEqual([{ type: "field", key: "foo", value: "bar", version: "baz" }])
})

test("mapConfig()", () => {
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
        },
        ping: {
          pong: { value: 0, version: "0x1234" }
        }
      }
    }
  }

  expect(mapConfig(config)).toEqual([
    {
      type: "section",
      key: "workbench",
      value: [
        { type: "field", key: "foo", value: "foobar", version: "0x1234" },
        { type: "field", key: "bar", value: "bazbuz", version: "0x1234" },
        {
          type: "section",
          key: "profiles",
          value: [
            {
              type: "section",
              key: "@posit-super-user",
              value: [
                { type: "field", key: "cpus", value: 5, version: "0x1234" },
                { type: "field", key: "mem", value: 1024, version: "0x1234" }
              ]
            },
            {
              type: "section",
              key: "ping",
              value: [{ type: "field", key: "pong", value: 0, version: "0x1234" }]
            }
          ]
        }
      ]
    }
  ])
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
