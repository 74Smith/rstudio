import { ConfigEditor } from "@/config_workarea/editor"
import { ConfigSchema, FieldSchema, SectionSchema } from "@/lib/api"
import { DraftConfig } from "@/lib/utils"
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

  const config: DraftConfig = [
    {
      type: "section",
      key: "workbench",
      value: [
        {
          type: "section",
          key: "foo",
          value: [
            { type: "field", key: "hello-world", value: { value: "baz", version: "buz" } },
            { type: "field", key: "goodbye-world", value: { value: "1", version: "2" } }
          ]
        },
        {
          type: "section",
          key: "bar",
          value: [{ type: "field", key: "ping", value: { value: "pong", version: "1234" } }]
        }
      ]
    }
  ]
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
