import { store, useAnyDirtyNodes, useAnyVersionMismatchError, useIsSectionDirty } from "@/lib/store"
import { act, renderHook } from "@testing-library/react"
import { beforeEach, describe, expect, test } from "vitest"
import { Config, FieldSchema, SectionSchema } from "./api"
import { buildField, buildSection, DraftSection } from "./utils"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

test("dirty states", () => {
  const schema: SectionSchema = {
    key: "section",
    name: "Section"
  }
  // Mock starts off clean
  act(() => {
    store.getState().setDraft(buildSection({ key: "mock", schema, dirty: false }))
  })
  const { result } = renderHook(() => useAnyDirtyNodes())
  expect(result.current).to.eq(false)

  // Mock is made dirty
  act(() => {
    store.getState().setDraft(buildSection({ key: "mock", schema, dirty: true }))
  })
  expect(result.current).to.eq(true)

  // Mock is reset to clean
  act(() => {
    store.getState().setDraft(buildSection({ key: "mock", schema, dirty: false }))
  })
  expect(result.current).to.eq(false)
})

test("setConfig sets `config`", () => {
  const config: Config = { key: "foo", fields: [{ key: "bar", value: "baz", version: "buz" }] }
  const barSchema: FieldSchema = { name: "bar", type: "string", default: "", description: "Foo String" }
  const fooSchema: SectionSchema = {
    key: "foo",
    name: "Foo Section",
    fields: [barSchema]
  }

  store.getState().setConfig(config, fooSchema)

  const expected: DraftSection = {
    type: "section",
    key: "foo",
    cid: expect.any(String) as string,
    schema: fooSchema,
    fields: [
      {
        cid: expect.any(String) as string,
        schema: barSchema,
        type: "field",
        key: "bar",
        value: "baz",
        version: "buz",
        errors: []
      }
    ],
    errors: []
  }

  // config stores a "draft" copy in a different format
  expect(store.getState().config).toMatchObject(expected)
})

test("useIsSectionDirty", () => {
  const config: Config = { key: "foo", fields: [{ key: "bar", value: "baz", version: "buz" }] }
  const barSchema: FieldSchema = { name: "bar", type: "string", default: "", description: "Foo String" }
  const fooSchema: SectionSchema = {
    key: "foo",
    name: "Foo Section",
    fields: [barSchema]
  }

  store.getState().setConfig(config, fooSchema)
  store.getState().setDirty(["foo", "bar"])

  const { result } = renderHook(() => useIsSectionDirty(fooSchema))
  expect(result.current).toBe(true)
})

describe("discover any version mismatch errors", () => {
  const barSchema: FieldSchema = { name: "bar", type: "string", default: "", description: "Bar String" }
  const bazSchema: FieldSchema = { name: "baz", type: "string", default: "", description: "Baz String" }
  const fooSchema: SectionSchema = {
    key: "foo",
    name: "Foo Section",
    fields: [barSchema, bazSchema]
  }

  test.each<{ case: string; config: Config; result: boolean }>([
    { case: "no error", config: { key: "foo", fields: [{ key: "bar", value: "baz", version: "buz" }] }, result: false },
    {
      case: "error but not version_mismatch",
      config: {
        key: "foo",
        fields: [
          { key: "bar", value: "baz", version: "buz", errors: [{ type: "constraint", level: "error", message: "aa" }] }
        ]
      },
      result: false
    },
    {
      case: "mismatch error on root",
      config: {
        key: "foo",
        errors: [{ type: "version_mismatch", level: "error", message: "aa" }],
        fields: [{ key: "bar", value: "baz", version: "buz" }]
      },
      result: true
    },
    {
      case: "mismatch error inside tree",
      config: {
        key: "foo",
        fields: [
          {
            key: "bar",
            value: "baz",
            version: "buz",
            errors: [{ type: "version_mismatch", level: "error", message: "aa" }]
          }
        ]
      },
      result: true
    },
    {
      case: "multiple mismatch errors at different levels",
      config: {
        key: "foo",
        errors: [{ type: "version_mismatch", level: "error", message: "aa" }],
        fields: [
          {
            key: "bar",
            value: "baz",
            version: "buz",
            errors: [{ type: "version_mismatch", level: "error", message: "bb" }]
          },
          {
            key: "baz",
            value: "yes",
            version: "buz",
            errors: [{ type: "version_mismatch", level: "error", message: "cc" }]
          }
        ]
      },
      result: true
    }
  ])("$case", ({ config, result }) => {
    store.getState().setConfig(config, fooSchema)
    const { result: dirty } = renderHook(() => useAnyVersionMismatchError())
    expect(dirty.current).toBe(result)
  })
})

describe("getParent()", () => {
  test("returns the parent", () => {
    // 2 child Sections
    const foo = buildSection({ key: "foo", schema: { key: "foo", name: "Foo Section" } })
    const bar = buildSection({ key: "bar", schema: { key: "bar", name: "Foo Section" } })
    // 1 child Field
    const baz = buildField({
      key: "baz",
      value: "",
      version: null,
      schema: { default: "", description: "A string", type: "string", name: "baz" }
    })
    // Parent
    const parent = buildSection({
      key: "parent",
      schema: { key: "parent", name: "Parent Section" },
      sections: [foo, bar],
      fields: [baz]
    })
    store.getState().setDraft(parent)

    expect(store.getState().getParent(foo)).toEqual(parent)
    expect(store.getState().getParent(bar)).toEqual(parent)
    expect(store.getState().getParent(baz)).toEqual(parent)
    expect(store.getState().getParent(parent)).toBeUndefined()
  })

  test("returns undefined if no parent", () => {
    const foo = buildSection({ key: "foo", schema: { key: "foo", name: "Foo Section" } })
    expect(store.getState().getParent(foo)).toBeUndefined()
  })
})
