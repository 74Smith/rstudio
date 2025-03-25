import { ConfigEditor } from "@/config_workarea/editor"
import { ConfigSchema, FieldSchema, SectionSchema } from "@/lib/api"
import { buildField, buildSection, DraftConfig } from "@/lib/utils"
import { render } from "@testing-library/react"
import { expect, test } from "vitest"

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
    <ConfigEditor config={config} schema={schema} filter={["workbench", "foo"]} onChange={onChange} />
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
