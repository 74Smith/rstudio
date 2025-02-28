import { store } from "@/lib/store"
import { beforeEach, expect, test } from "vitest"
import { ConfigClient } from "./config_client"
import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { mapConfig } from "@/lib/utils"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

test("getChanges() returns no changes if the values and draftValues are identical", () => {
  const client = new ConfigClient(store)

  const lastFetchedConfig = {
    foo: {
      bar: {
        version: "34324",
        value: "ffdsdf"
      }
    }
  }

  const config = mapConfig(lastFetchedConfig)

  store.setState({ config, lastFetchedConfig })

  expect(client.getChanges()).toEqual([])
})

test("variety of mutations", () => {
  const client = new ConfigClient(store)

  // Setup the values and draftValues to be identical.
  client.store.setState({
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
  client.store.getState().updateValue(["foo", "bar"], "xyz")

  // Updates to a section are ignored.
  client.store.getState().updateValue(["foo"], "foo")

  // Perform insert
  client.store.getState().insertSection(["foo"], "baz", { ping: { value: "pong", version: "1234" } })

  // Perform removal of an already existing value
  client.store.getState().clearValue(["foo", "ping"])

  client.store.getState().removeSection(["foo", "pong"])

  // Perform an insert and removal
  client.store.getState().insertSection(["foo"], "remove", MOCK_RESOURCE_LIMIT)
  client.store.getState().removeSection(["foo", "remove"])

  // Try to remove a key that doesn't exist
  client.store.getState().removeSection(["this key does not exist"])
  client.store.getState().clearValue(["this key does not exist"])

  // Check that the new state is correct
  expect(client.store.getState().config).toEqual([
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
  expect(client.store.getState().lastFetchedConfig).toEqual({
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
