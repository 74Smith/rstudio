import { expect, test } from "vitest"
import { cn, ConfigNode, findConfig, findSchemaNode, mapConfig } from "./utils"
import { Config } from "./api"
import { MOCK_SCHEMA, MOCK_VALUES } from "./mocks"

test("cn() takes an array of strings", () => {
  expect(cn(["foo", "bar"])).toBe("foo bar")
})

test("cn() takes a simple string", () => {
  expect(cn("foo bar")).toBe("foo bar")
})

test("cn() takes a simple string with extra whitespace", () => {
  expect(cn("foo       bar")).toBe("foo bar")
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

test("findConfig", () => {
  const config: ConfigNode[] = [["foo", { value: "1", version: "b" }]]
  expect(findConfig(config, ["foo"])).toEqual([["foo", { value: "1", version: "b" }]])
})

test("findConfig", () => {
  const config: ConfigNode[] = [
    ["foo", { value: "1", version: "a" }],
    ["bar", { value: "2", version: "b" }]
  ]
  expect(findConfig(config, ["bar"])).toEqual([["bar", { value: "2", version: "b" }]])
})

test("findConfig", () => {
  const config: ConfigNode[] = [
    [
      "general",
      [
        ["foo", { value: "1", version: "a" }],
        ["bar", { value: "2", version: "b" }]
      ]
    ]
  ]
  expect(findConfig(config, ["bar"])).toEqual([])

  const foo = ["foo", { value: "1", version: "a" }]
  expect(findConfig(config, ["general", "foo"])).toEqual([foo])
})

test("findConfig", () => {
  const config: ConfigNode[] = [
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
  expect(findConfig(config, ["bar"])).toEqual([])

  expect(findConfig(config, ["general", "focus", "foo"])).toEqual([["foo", { value: "1", version: "a" }]])

  expect(findConfig(config, ["general", "focus"])).toEqual([
    [
      "focus",
      [
        ["foo", { value: "1", version: "a" }],
        ["bar", { value: "2", version: "b" }]
      ]
    ]
  ])
})

test("findConfig with the mocks, missing workbench prefix", () => {
  expect(findConfig(mapConfig(MOCK_VALUES), ["distributedWorkloads", "local", "resourceProfiles"])).toEqual([])
})

test("findSchema", () => {
  const schema = MOCK_SCHEMA

  const s = findSchemaNode(schema, ["workbench", "distributedWorkloads"])

  expect(s).toEqual(MOCK_SCHEMA.sections[0])

  expect(findSchemaNode(schema, ["workbench", "distributedWorkloads", "local", "resourceLimits"])).toEqual(
    MOCK_SCHEMA.sections[0].sections[0].sections[0]
  )

  expect(
    findSchemaNode(schema, ["workbench", "distributedWorkloads", "local", "resourceLimits", "allow-custom-resources"])
  ).toEqual(MOCK_SCHEMA.sections[0].sections[0].sections[0].fields[0])
})
