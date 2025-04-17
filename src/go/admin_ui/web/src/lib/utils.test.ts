import { expect, test, describe, vitest } from "vitest"
import { Config, ConfigSchema, FieldSchema, Section, SectionSchema } from "./api"
import { MOCK_SCHEMA, MOCK_VALUES } from "./mocks"
import {
  buildField,
  buildSection,
  callIfHasBeenNSeconds,
  cn,
  DraftConfig,
  DraftField,
  DraftNode,
  DraftSection,
  fieldValueToString,
  findDraft,
  findSchemaNode,
  findTitle,
  mapDraftConfigToRequestBody,
  mapSection,
  traverse
} from "./utils"
import { store } from "./store"

function buildFieldSchema(name: string, value: Partial<FieldSchema> = {}): FieldSchema {
  return {
    ...value,
    name,
    default: "",
    description: "A string",
    type: "string"
  }
}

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
    key: "root",
    fields: [{ key: "foo", value: "bar", version: "baz" }]
  }

  expect(mapSection(section, schema)).toMatchObject({
    cid: expect.any(String) as string,
    key: "root",
    type: "section",
    fields: [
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
    key: "root",
    sections: [{ key: "foo", fields: [{ key: "bar", value: "baz", version: "buz" }] }]
  }

  expect(mapSection(section, schema)).toMatchObject({
    cid: expect.any(String) as string,
    key: "root",
    type: "section",
    sections: [
      {
        cid: expect.any(String) as string,
        type: "section",
        key: "foo",
        fields: [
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
  const barField: FieldSchema = { type: "string", default: "", description: "Foo String", name: "bar" }
  const profile: SectionSchema = {
    key: "",
    name: "Profile",
    multiValued: true,
    fields: [barField]
  }
  const profiles: SectionSchema = {
    key: "profiles",
    name: "Profiles Section",
    sections: [profile]
  }
  const schema: SectionSchema = {
    key: "root",
    name: "Root Config",
    sections: [profiles]
  }
  const section: Section = {
    key: "root",
    sections: [
      {
        key: "profiles",
        sections: [
          {
            key: "example1",
            fields: [
              {
                key: "bar",
                value: "bar",
                version: "baz"
              }
            ]
          },
          {
            key: "example2",
            fields: [{ key: "bar", value: "bar", version: "baz" }]
          }
        ]
      }
    ]
  }

  expect(mapSection(section, schema)).toMatchObject({
    cid: expect.any(String) as string,
    type: "section",
    key: "root",
    sections: [
      {
        cid: expect.any(String) as string,
        key: "profiles",
        schema: profiles,
        type: "section",
        sections: [
          {
            cid: expect.any(String) as string,
            schema: profile,
            type: "section",
            key: "example1",
            fields: [
              {
                cid: expect.any(String) as string,
                schema: barField,
                type: "field",
                value: "bar",
                version: "baz"
              }
            ]
          },
          {
            cid: expect.any(String) as string,
            schema: profile,
            type: "section",
            key: "example2",
            fields: [
              {
                cid: expect.any(String) as string,
                schema: barField,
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
    key: "workbench",
    fields: [
      {
        key: "foo",
        value: "foobar",
        version: "0x1234"
      },
      {
        key: "bar",
        value: "bazbuz",
        version: "0x1234"
      }
    ],
    sections: [
      {
        key: "profiles",
        sections: [
          {
            key: "@posit-super-user",
            fields: [
              { key: "cpus", value: 5, version: "0x1234" },
              { key: "mem", value: 1024, version: "0x1234" }
            ]
          }
        ]
      }
    ]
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
    fields: [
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
      }
    ],
    sections: [
      {
        schema: profilesSchema,
        cid: expect.any(String) as string,
        type: "section",
        key: "profiles",
        sections: [
          {
            schema: profileSchema,
            cid: expect.any(String) as string,
            type: "section",
            key: "@posit-super-user",
            fields: [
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
    const config: DraftField = buildField({ key: "foo", value: "1", version: "b", schema: buildFieldSchema("foo") })

    expect(findDraft(config, [])).toBeUndefined()
  })

  test("findDraft with 1 field", () => {
    const config: DraftField = buildField({ key: "foo", value: "1", version: "b", schema: buildFieldSchema("foo") })

    // Find a non-existant field
    expect(findDraft(config, ["not a real key"])).toBeUndefined()

    // Can find the field
    expect(findDraft(config, ["foo"])).toEqual(config)
  })

  test("findDraft with 1 section", () => {
    const config: DraftSection = buildSection({
      key: "bar",
      fields: [buildField({ key: "foo", value: "1", version: "b", schema: buildFieldSchema("foo") })],
      schema: {
        key: "bar",
        name: "Bar Section"
      }
    })

    // Find a non-existant field
    expect(findDraft(config, ["not a real key!!"])).toBeUndefined()

    // Find the section
    expect(findDraft(config, ["bar"])).toEqual(config)

    // Find the field
    expect(findDraft(config, ["bar", "foo"])).toEqual(config.fields?.[0])
  })

  test("findDraft with a DraftConfig with 1 section with 2 fields", () => {
    const foo: DraftField = buildField({ key: "foo", value: "1", version: "a", schema: buildFieldSchema("foo") })
    const bar: DraftField = buildField({ key: "bar", value: "2", version: "b", schema: buildFieldSchema("bar") })
    const config: DraftConfig = buildSection({
      key: "general",
      fields: [foo, bar],
      schema: {
        key: "general",
        name: "General Section"
      }
    })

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
    const foo: DraftField = buildField({ key: "foo", value: "1", version: "a", schema: buildFieldSchema("foo") })
    const bar: DraftField = buildField({ key: "bar", value: "2", version: "b", schema: buildFieldSchema("bar") })
    const focus: DraftSection = buildSection({
      key: "focus",
      fields: [foo, bar],
      schema: {
        key: "focus",
        name: "Focus Section"
      }
    })

    const general: DraftSection = buildSection({
      key: "general",
      sections: [focus],
      schema: {
        key: "general",
        name: "General Section"
      }
    })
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

  expect(s).toEqual(MOCK_SCHEMA.sections?.[1])

  expect(findSchemaNode(schema, ["workbench", "distributedWorkloads", "local", "resourceLimits"])).toEqual(
    MOCK_SCHEMA.sections?.[1].sections?.[0].sections?.[0]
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
  ).toEqual(MOCK_SCHEMA.sections?.[1].sections?.[0].sections?.[0].sections?.[0].fields?.[0])
})

describe("map draft config to request body", () => {
  test("mapDraftConfigToRequestBody with a Config", () => {
    const titleistSchema = buildFieldSchema("titleist")
    const bar2Schema = buildFieldSchema("bar")
    const pingSchema: SectionSchema = {
      key: "ping",
      name: "Ping Section",
      fields: [bar2Schema, titleistSchema]
    }
    const barSchema = buildFieldSchema("bar")
    const schema: SectionSchema = {
      key: "foo",
      name: "Foo Section",
      fields: [barSchema],
      sections: [pingSchema]
    }
    const nodes = buildSection({
      key: "foo",
      schema,
      fields: [buildField({ schema: barSchema, key: "bar", value: "bar", version: "1234", dirty: true })],
      sections: [
        buildSection({
          schema: pingSchema,
          key: "ping",
          fields: [
            buildField({ schema: bar2Schema, key: "bar", value: "bar", version: "1234" }),
            buildField({ schema: titleistSchema, key: "titleist", value: "ping", version: "1234" })
          ]
        })
      ]
    })

    const config = mapDraftConfigToRequestBody(nodes)

    expect(config).toMatchObject({
      key: "foo",
      fields: [{ key: "bar", value: "bar", version: "1234" }]
    })
  })

  test("mapDraftConfigToRequestBody", () => {
    const schema: SectionSchema = {
      key: "foo",
      name: "Foo Section",
      fields: [buildFieldSchema("bar"), buildFieldSchema("baz"), buildFieldSchema("buz")],
      sections: [{ key: "ping", name: "Ping Section", fields: [buildFieldSchema("pong")] }]
    }

    const config: Config = {
      key: "foo",
      fields: [
        {
          key: "bar",
          // Field with a value
          value: "baz",
          version: "1234"
        },
        {
          key: "baz",
          // New field (no version)
          value: "baz"
        },
        {
          key: "buz",
          // Deleting a field (version present, no value)
          value: null,
          version: "1234"
        }
      ],
      sections: [
        // Ping section and its children are not dirty and will be removed.
        {
          key: "ping",
          fields: [
            {
              key: "pong",
              // New field (no version)
              value: null
            }
          ]
        }
      ]
    }

    // Util function to setup test
    const change = <T extends DraftField | DraftNode>(key: string[], nodes: DraftSection, updates: Partial<T>) => {
      const node = findDraft(nodes, key)
      if (!node) {
        return
      }

      Object.assign(node, updates)
    }

    // Config -> DraftNode
    const x = mapSection(config, schema)

    // Mark fields dirty
    change(["foo", "bar"], x, { value: "new bar" }) // change the value
    change(["foo", "baz"], x, { rename: "baz", key: "", source: undefined }) // this is what a new field looks like
    change(["foo", "buz"], x, { remove: true }) // remove an existing field

    expect(mapDraftConfigToRequestBody(x)).toMatchObject({
      key: "foo",
      fields: [
        {
          key: "bar",
          // Field with a value
          value: "new bar",
          version: "1234"
        },
        {
          key: "",
          rename: "baz",
          // New field (no version)
          value: "baz"
        },
        {
          key: "buz",
          remove: true,
          // Deleting a field (version present, no value)
          value: null,
          version: "1234"
        }
      ]
    })
  })

  test("mapDraftConfigToRequestBody round-trip", () => {
    const draft = mapSection(MOCK_VALUES, MOCK_SCHEMA) // DraftConfig
    const end = mapDraftConfigToRequestBody(draft) // Config
    // there are no changes in this object to it should be undefined
    expect(end).toBe(undefined)
  })

  test("mapDraftConfigToRequestBody with a null string and null string-list", () => {
    const draft: DraftSection = buildSection({
      key: "root",
      schema: { key: "root", name: "Root Schema" },
      fields: [
        buildField({
          key: "foo",
          schema: { name: "foo", type: "string", default: null, description: "Foo Value" },
          value: null,
          version: "1234"
        }),
        buildField({
          key: "baz",
          schema: { name: "baz", type: "string-list", default: null, description: "Baz Value" },
          value: ["", "baz"],
          version: "1234"
        })
      ]
    })

    const value = mapDraftConfigToRequestBody(draft)
    expect(value).toEqual({
      fields: [
        {
          key: "foo",
          remove: undefined,
          rename: undefined,
          value: null,
          version: "1234"
        },
        {
          key: "baz",
          remove: undefined,
          rename: undefined,
          value: ["baz"],
          version: "1234"
        }
      ],
      key: "root",
      sections: []
    })
  })
})

describe("descriptive printing function outputs", () => {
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
  const bar = buildField({ key: "bar", value: 42, dirty: true, schema: buildFieldSchema("bar") })
  const baz = buildField({ key: "baz", value: 42, dirty: false, schema: buildFieldSchema("bar") })
  const buz = buildField({ key: "buz", value: 42, dirty: true, schema: buildFieldSchema("bar") })
  const nestedBar = buildField({
    key: "nested-bar",
    value: 42,

    dirty: true,
    schema: buildFieldSchema("nested-bar")
  })
  const nestedBaz = buildField({
    key: "nested-baz",
    value: 42,

    dirty: false,
    schema: buildFieldSchema("nested-baz")
  })
  const nestedBuz = buildField({
    key: "nested-buz",
    value: 42,

    dirty: true,
    schema: buildFieldSchema("nested-buz")
  })
  const nestedSection = buildSection({
    key: "nested-section",
    dirty: true,
    fields: [nestedBar, nestedBaz, nestedBuz],
    schema: { key: "nested-section", name: "Nested Section" }
  })
  const config: DraftSection = buildSection({
    key: "foo",
    fields: [bar, baz, buz],
    sections: [nestedSection],
    schema: {
      key: "foo",
      name: "Foo Section"
    }
  })
  const result = traverse(config, (node: DraftNode) => {
    return Boolean(node.dirty)
  })

  expect(result).toMatchObject([nestedSection, nestedBar, nestedBuz, bar, buz])
})

test("traverse can find dirty schemas", () => {
  const bar = buildField({ key: "bar", value: 42, dirty: true, schema: buildFieldSchema("bar") })
  const baz = buildField({ key: "baz", value: 42, dirty: false, schema: buildFieldSchema("baz") })
  const buz = buildField({ key: "buz", value: 42, dirty: true, schema: buildFieldSchema("buz") })
  const config: DraftSection = buildSection({
    key: "foo",
    fields: [bar, baz, buz],
    schema: { key: "foo", name: "Foo Section" }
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

test("findParentIT", () => {
  const barField: FieldSchema = { type: "string", default: "", description: "Foo String", name: "bar" }
  const profile: SectionSchema = {
    key: "",
    name: "Profile",
    multiValued: true,
    fields: [barField]
  }
  const profiles: SectionSchema = {
    key: "profiles",
    name: "Profiles Section",
    sections: [profile]
  }
  const schema: SectionSchema = {
    key: "root",
    name: "Root Config",
    sections: [profiles]
  }
  const section: Section = {
    key: "root",
    sections: [
      {
        key: "profiles",
        sections: [
          {
            key: "example1",
            fields: [
              {
                key: "bar",
                value: "bar",
                version: "baz"
              }
            ]
          },
          {
            key: "example2",
            fields: [{ key: "bar", value: "bar", version: "baz" }]
          }
        ]
      }
    ]
  }

  const node = mapSection(section, schema)
  store.getState().setDraft(node)

  expect(findTitle(node)).toEqual("Root Config")
  const profilesSection = node.sections?.[0]
  if (!profilesSection) {
    throw new Error("Missing Profiles Section")
  }
  expect(findTitle(profilesSection)).toEqual("Profiles Section")

  const profileSection = node.sections?.[0].sections?.[0]
  if (!profileSection) {
    throw new Error("Missing Profile Section")
  }
  expect(findTitle(profileSection)).toEqual("Profiles Section : example1")
  // expect(findParentTitle(nestedSection)).toEqual("Foo Section")
})

test("callIfHasBeenNSeconds", () => {
  const callback = vitest.fn()
  const key = "foo"
  const timeout = 10

  // Callback is called first
  callIfHasBeenNSeconds(key, timeout, callback)
  expect(callback).toHaveBeenCalledTimes(1)

  // Callback is not called if within the timeout
  callIfHasBeenNSeconds(key, timeout, callback)
  expect(callback).toHaveBeenCalledTimes(1)

  // After twenty seconds, there is another callback
  const future = new Date(new Date().getTime() + 20 * 1000)
  vitest.setSystemTime(future)
  callIfHasBeenNSeconds(key, timeout, callback)
  expect(callback).toHaveBeenCalledTimes(2)
})
