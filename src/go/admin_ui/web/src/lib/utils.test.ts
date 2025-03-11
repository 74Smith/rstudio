import { expect, test } from "vitest"
import { Config, ConfigSchema, FieldSchema, Section, SectionSchema } from "./api"
import { MOCK_SCHEMA, MOCK_VALUES } from "./mocks"
import { cn, DraftConfig, findDraft, findSchemaNode, mapConfig, mapConfigToRequestBody, mapSection } from "./utils"

test("cn() takes an array of strings", () => {
  expect(cn(["foo", "bar"])).toBe("foo bar")
})

test("cn() takes a simple string", () => {
  expect(cn("foo bar")).toBe("foo bar")
})

test("cn() takes a simple string with extra whitespace", () => {
  expect(cn("foo       bar")).toBe("foo bar")
})

test("mapSection()", () => {
  const section: Section = {
    foo: { value: "bar", version: "baz" }
  }
  expect(mapSection(section)).toEqual([["foo", { value: "bar", version: "baz" }]])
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
    [
      "workbench",
      [
        ["foo", { value: "foobar", version: "0x1234" }],
        ["bar", { value: "bazbuz", version: "0x1234" }],
        [
          "profiles",
          [
            [
              "@posit-super-user",
              [
                ["cpus", { value: 5, version: "0x1234" }],
                ["mem", { value: 1024, version: "0x1234" }]
              ]
            ],
            ["ping", [["pong", { value: 0, version: "0x1234" }]]]
          ]
        ]
      ]
    ]
  ])
})

test("findDraft with 1 field", () => {
  const config: DraftConfig = [["foo", { value: "1", version: "b" }]]
  expect(findDraft(config, ["foo"])).toEqual(["foo", { value: "1", version: "b" }])
})

test("findDraft with 2 fields", () => {
  const config: DraftConfig = [
    ["foo", { value: "1", version: "a" }],
    ["bar", { value: "2", version: "b" }]
  ]
  expect(findDraft(config, ["bar"])).toEqual(["bar", { value: "2", version: "b" }])
})

test("findDraft with a section with 2 fields", () => {
  const config: DraftConfig = [
    [
      "general",
      [
        ["foo", { value: "1", version: "a" }],
        ["bar", { value: "2", version: "b" }]
      ]
    ]
  ]
  expect(findDraft(config, ["bar"])).toBeUndefined()

  const foo = ["foo", { value: "1", version: "a" }]
  expect(findDraft(config, ["general", "foo"])).toEqual(foo)
})

test("findDraft with an empty filter returns entire Config", () => {
  const config: DraftConfig = [
    ["foo", { value: "1", version: "a" }],
    ["bar", { value: "2", version: "b" }]
  ]
  expect(findDraft(config, [])).toEqual([
    ["foo", { value: "1", version: "a" }],
    ["bar", { value: "2", version: "b" }]
  ])
})

test("findDraft returns an empty array if not found", () => {
  expect(findDraft([], ["foo"])).toBeUndefined()
})

test("findDraft with a nested section", () => {
  const config: DraftConfig = [
    [
      "general",
      [
        [
          "focus",
          [
            ["foo", { value: "1", version: "a" }],
            ["bar", { value: "2", version: "b" }]
          ]
        ]
      ]
    ]
  ]
  expect(findDraft(config, ["bar"])).toBeUndefined()

  expect(findDraft(config, ["general", "focus", "foo"])).toEqual(["foo", { value: "1", version: "a" }])

  expect(findDraft(config, ["general", "focus"])).toEqual([
    "focus",
    [
      ["foo", { value: "1", version: "a" }],
      ["bar", { value: "2", version: "b" }]
    ]
  ])
})

test("findDraft with the mocks, missing workbench prefix", () => {
  expect(findDraft(mapConfig(MOCK_VALUES), ["distributedWorkloads", "local", "resourceProfiles"])).toBeUndefined()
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
    findSchemaNode(schema, ["workbench", "distributedWorkloads", "local", "resourceLimits", "allow-custom-resources"])
  ).toEqual(MOCK_SCHEMA.sections[1].sections[0].sections[0].fields[0])
})

test("mapConfigToRequestBody with a Config", () => {
  const dirtyKeys = [["foo", "bar"]]
  const nodes: DraftConfig = [
    ["foo", [["bar", { value: "bar", version: "1234" }]]],
    [
      "ping",
      [
        ["bar", { value: "bar", version: "1234" }],
        ["titleist", [["pong", { value: "ping", version: "1234" }]]]
      ]
    ]
  ]

  const config = mapConfigToRequestBody(nodes, dirtyKeys)

  expect(config).toEqual({
    foo: {
      bar: {
        value: "bar",
        version: "1234"
      }
    }
  })
})

test("mapConfigToRequestBody", () => {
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

  expect(mapConfigToRequestBody(mapConfig(config), dirtyKeys)).toEqual({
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

test("mapConfigToRequestBody with no nodes", () => {
  expect(mapConfigToRequestBody([], [])).toEqual({})
})

test("mapConfigToRequestBody round-trip", () => {
  // Config -> DraftConfig -> Config
  const config = MOCK_VALUES // Config
  const draft = mapConfig(config) // DraftConfig
  const end = mapConfigToRequestBody(draft, []) // Config
  expect(end).toEqual({})
})
