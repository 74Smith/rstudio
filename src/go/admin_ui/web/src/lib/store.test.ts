import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { store, useAnyDirtyNodes, useIsSectionDirty } from "@/lib/store"
import { beforeEach, expect, test } from "vitest"
import { buildField, buildSection, buildDraft, DraftField, DraftSection, DraftNode, isDraftSection } from "./utils"
import { act, renderHook } from "@testing-library/react"
import { FieldSchema, SectionSchema } from "./api"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

function buildFieldSchema(name: string, value: Partial<FieldSchema> = {}): FieldSchema {
  return {
    ...value,
    name,
    default: "",
    description: "A string",
    type: "string"
  }
}

test("dirty states", () => {
  const schema: SectionSchema = {
    key: "section",
    name: "Section"
  }
  // Mock starts off clean
  act(() => {
    store.getState().setDraft(buildSection({ key: "mock", value: [], schema, dirty: false }))
  })
  const { result } = renderHook(() => useAnyDirtyNodes())
  expect(result.current).to.eq(false)

  // Mock is made dirty
  act(() => {
    store.getState().setDraft(buildSection({ key: "mock", value: [], schema, dirty: true }))
  })
  expect(result.current).to.eq(true)

  // Mock is reset to clean
  act(() => {
    store.getState().setDraft(buildSection({ key: "mock", value: [], schema, dirty: false }))
  })
  expect(result.current).to.eq(false)
})

test("setConfig sets both `config` and `lastFetchedConfig`", () => {
  const config = { foo: { bar: { value: "baz", version: "buz" } } }
  const barSchema: FieldSchema = { name: "bar", type: "string", default: "", description: "Foo String" }
  const fooSchema: SectionSchema = {
    key: "foo",
    name: "Foo Section",
    fields: [barSchema]
  }
  const schema: SectionSchema = {
    key: "root",
    name: "Root Config",
    sections: [fooSchema]
  }

  store.getState().setConfig(config, schema)

  const expected: DraftNode = {
    type: "section",
    key: "root",
    cid: expect.any(String) as string,
    schema,
    value: [
      {
        type: "section",
        key: "foo",
        cid: expect.any(String) as string,
        schema: fooSchema,
        value: [
          {
            cid: expect.any(String) as string,
            schema: barSchema,
            type: "field",
            key: "bar",
            value: "baz",
            version: "buz"
          }
        ]
      }
    ]
  }

  // lastFetchedConfig stores what is returned by the API unedited.
  expect(store.getState().lastFetchedConfig).toMatchObject(expected)

  // config stores a "draft" copy in a different format
  expect(store.getState().config).toEqual(buildDraft(expected))

  const draft = store.getState().config
  if (!isDraftSection(draft)) {
    throw new Error("Expected draft to be a section")
  }
  expect(draft.value[0].source).toBeDefined()
})

test.skip("variety of config mutations", () => {
  // Setup the values and draftValues to be identical.
  const bar: DraftField = buildField({
    key: "bar",
    value: "abc",
    version: "1234",
    schema: buildFieldSchema("bar")
  })
  const ping: DraftField = buildField({ key: "ping", value: "pong", version: "5678", schema: buildFieldSchema("ping") })
  const foo: DraftSection = buildSection({
    key: "foo",
    value: [bar, ping],
    schema: {
      key: "foo",
      name: "Foo Section"
    }
  })
  store.setState({
    config: [foo],
    lastFetchedConfig: {
      foo: {
        bar: {
          version: "1234",
          value: "abc"
        },
        ping: {
          version: "5678",
          value: "pong"
        }
      }
    }
  })

  // Perform update
  store.getState().updateValue(["foo", "bar"], "xyz")
  const updatedBar = { type: "field", key: "bar", value: { value: "xyz", version: "1234" } }
  expect(store.getState().config).toEqual([
    {
      type: "section",
      key: "foo",
      value: [updatedBar, ping]
    }
  ])

  // Updates to a section are ignored.
  store.getState().updateValue(["foo"], "foo")
  expect(store.getState().config).toEqual([
    {
      type: "section",
      key: "foo",
      value: [updatedBar, ping]
    }
  ])

  // Perform insert
  store.getState().insertSection(["foo"], "baz", { ping: { value: "pong", version: "1234" } })
  expect(store.getState().config).toEqual([
    {
      type: "section",
      key: "foo",
      value: [
        updatedBar,
        ping,
        {
          type: "section",
          key: "baz",
          value: [{ type: "field", key: "ping", value: { value: "pong", version: "1234" } }]
        }
      ]
    }
  ])

  // Perform removal of an already existing value
  store.getState().clearValue(["foo", "ping"])
  expect(store.getState().config).toEqual([
    {
      type: "section",
      key: "foo",
      value: [
        updatedBar,
        { type: "field", key: "ping", value: null },
        {
          type: "section",
          key: "baz",
          value: [{ type: "field", key: "ping", value: { value: "pong", version: "1234" } }]
        }
      ]
    }
  ])

  // Perform an insert and removal
  store.getState().insertSection(["foo"], "remove", MOCK_RESOURCE_LIMIT)
  store.getState().removeSection(["foo", "remove"])
  expect(store.getState().config).toEqual([
    {
      type: "section",
      key: "foo",
      value: [
        updatedBar,
        { type: "field", key: "ping", value: null },
        {
          type: "section",
          key: "baz",
          value: [{ type: "field", key: "ping", value: { value: "pong", version: "1234" } }]
        }
      ]
    }
  ])

  // Try to remove a key that doesn't exist
  store.getState().removeSection(["this key does not exist"])
  store.getState().clearValue(["this key does not exist"])

  // Check that the new state is correct
  expect(store.getState().config).toEqual([
    {
      type: "section",
      key: "foo",
      value: [
        updatedBar,
        { type: "field", key: "ping", value: null },
        {
          type: "section",
          key: "baz",
          value: [{ type: "field", key: "ping", value: { value: "pong", version: "1234" } }]
        }
      ]
    }
  ])

  // lastFetchedConfig should remain unchanged
  expect(store.getState().lastFetchedConfig).toEqual({
    foo: {
      bar: {
        version: "1234",
        value: "abc"
      },
      ping: {
        version: "5678",
        value: "pong"
      }
    }
  })
})

test("useIsSectionDirty", () => {
  const config = { foo: { bar: { value: "baz", version: "buz" } } }
  const barSchema: FieldSchema = { name: "bar", type: "string", default: "", description: "Foo String" }
  const fooSchema: SectionSchema = {
    key: "foo",
    name: "Foo Section",
    fields: [barSchema]
  }
  const schema: SectionSchema = {
    key: "root",
    name: "Root Config",
    sections: [fooSchema]
  }

  store.getState().setConfig(config, schema)
  store.getState().setDirty(["root", "foo", "bar"])

  const { result } = renderHook(() => useIsSectionDirty(fooSchema))
  expect(result.current).toBe(true)
})
