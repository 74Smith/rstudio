import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { store } from "@/lib/store"
import { beforeEach, expect, test } from "vitest"
import { DraftField, DraftSection } from "./utils"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

test("dirty states", () => {
  const FOO = ["foo"]
  // FOO starts off clean
  expect(store.getState().dirtyKeys.includes(FOO)).toBe(false)

  // Set FOO to dirty
  store.getState().setDirty(FOO, true)
  expect(store.getState().dirtyKeys.includes(FOO)).toBe(true)

  // cannot set FOO to dirty again / it's idempotent
  store.getState().setDirty(FOO, true)
  expect(store.getState().dirtyKeys.length).toBe(1)

  // Set FOO to be clean
  store.getState().setDirty(FOO, false)
  expect(store.getState().dirtyKeys.includes(FOO)).toBe(false)
})

test("setConfig sets both `config` and `lastFetchedConfig`", () => {
  const config = { foo: { bar: { value: "baz", version: "buz" } } }
  store.getState().setConfig(config)

  const expected = {
    type: "section",
    key: "foo",
    value: [{ type: "field", key: "bar", value: "baz", version: "buz" }]
  }

  // lastFetchedConfig stores what is returned by the API unedited.
  expect(store.getState().lastFetchedConfig).toEqual(expected)

  // config stores a "draft" copy in a different format
  expect(store.getState().config).toEqual(expected)
})

test.skip("variety of config mutations", () => {
  // Setup the values and draftValues to be identical.
  const bar: DraftField = { type: "field", key: "bar", value: "abc", version: "1234" }
  const ping: DraftField = { type: "field", key: "ping", value: "pong", version: "5678" }
  const foo: DraftSection = { type: "section", key: "foo", value: [bar, ping] }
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
