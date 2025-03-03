import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { store } from "@/lib/store"
import { beforeEach, expect, test } from "vitest"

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

  // Set FOO to be clean
  store.getState().setDirty(FOO, false)
  expect(store.getState().dirtyKeys.includes(FOO)).toBe(false)
})

test("setConfig sets both `config` and `lastFetchedConfig`", () => {
  const config = { foo: { bar: { value: "baz", version: "buz" } } }
  store.getState().setConfig(config)

  // lastFetchedConfig stores what is returned by the API unedited.
  expect(store.getState().lastFetchedConfig).toEqual(config)

  // config stores a "draft" copy in a different format
  expect(store.getState().config).toEqual([["foo", [["bar", { value: "baz", version: "buz" }]]]])
})

test("variety of config mutations", () => {
  // Setup the values and draftValues to be identical.
  store.setState({
    config: [
      [
        "foo",
        [
          [
            "bar",
            {
              version: "1234",
              value: "abc"
            }
          ],
          [
            "ping",
            {
              version: "5678",
              value: "pong"
            }
          ]
        ]
      ]
    ],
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
  expect(store.getState().config).toEqual([
    [
      "foo",
      [
        [
          "bar",
          {
            version: "1234",
            value: "xyz"
          }
        ],
        [
          "ping",
          {
            version: "5678",
            value: "pong"
          }
        ]
      ]
    ]
  ])

  // Updates to a section are ignored.
  store.getState().updateValue(["foo"], "foo")
  expect(store.getState().config).toEqual([
    [
      "foo",
      [
        [
          "bar",
          {
            version: "1234",
            value: "xyz"
          }
        ],
        [
          "ping",
          {
            version: "5678",
            value: "pong"
          }
        ]
      ]
    ]
  ])

  // Perform insert
  store.getState().insertSection(["foo"], "baz", { ping: { value: "pong", version: "1234" } })
  expect(store.getState().config).toEqual([
    [
      "foo",
      [
        [
          "bar",
          {
            version: "1234",
            value: "xyz"
          }
        ],
        [
          "ping",
          {
            version: "5678",
            value: "pong"
          }
        ],
        ["baz", [["ping", { value: "pong", version: "1234" }]]]
      ]
    ]
  ])

  // Perform removal of an already existing value
  store.getState().clearValue(["foo", "ping"])
  expect(store.getState().config).toEqual([
    [
      "foo",
      [
        [
          "bar",
          {
            version: "1234",
            value: "xyz"
          }
        ],
        [
          "ping",
          {
            version: "5678",
            value: null
          }
        ],
        ["baz", [["ping", { value: "pong", version: "1234" }]]]
      ]
    ]
  ])

  // Perform an insert and removal
  store.getState().insertSection(["foo"], "remove", MOCK_RESOURCE_LIMIT)
  store.getState().removeSection(["foo", "remove"])
  expect(store.getState().config).toEqual([
    [
      "foo",
      [
        [
          "bar",
          {
            version: "1234",
            value: "xyz"
          }
        ],
        [
          "ping",
          {
            version: "5678",
            value: null
          }
        ],
        ["baz", [["ping", { value: "pong", version: "1234" }]]]
      ]
    ]
  ])

  // Try to remove a key that doesn't exist
  store.getState().removeSection(["this key does not exist"])
  store.getState().clearValue(["this key does not exist"])

  // Check that the new state is correct
  expect(store.getState().config).toEqual([
    [
      "foo",
      [
        [
          "bar",
          {
            version: "1234",
            value: "xyz"
          }
        ],
        [
          "ping",
          {
            version: "5678",
            value: null
          }
        ],
        ["baz", [["ping", { value: "pong", version: "1234" }]]]
      ]
    ]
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
