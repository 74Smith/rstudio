import { store } from "@/lib/store"
import { beforeEach, expect, test } from "vitest"
import { ConfigClient } from "./config_client"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

test("changes() returns no changes if the values and draftValues are identical", () => {
  const client = new ConfigClient(store)
  const values = {
    "foo.bar": {
      version: "34324",
      value: "ffdsdf"
    }
  }

  const draftValues = {
    "foo.bar": {
      version: "34324",
      value: "ffdsdf"
    }
  }
  store.setState({ values, draftValues })

  expect(client.changes()).toEqual([])
})

test("changes() returns a list of add, update, and remove actions in the draft", () => {
  const client = new ConfigClient(store)

  // Setup the values and draftValues to be identical.
  client.store.setState({
    values: {
      "foo.bar": {
        version: "1234",
        value: "abc"
      },
      "foo.ping": {
        version: "5678",
        value: "pong"
      }
    },
    draftValues: {
      "foo.bar": {
        version: "1234",
        value: "abc"
      },
      "foo.ping": {
        version: "5678",
        value: "pong"
      }
    }
  })

  // Perform update
  client.store.getState().updateValue("foo.bar", "xyz")

  // Perform insert
  client.store.getState().insertValue("foo.baz", "buz")

  // Perform removal of an already existing value
  client.store.getState().clearValue("foo.ping")

  // Perform an insert and removal
  client.store.getState().insertValue("insert.remove", "backtoback")
  client.store.getState().clearValue("insert.remove")

  // Try to remove a key that doesn't exist
  client.store.getState().clearValue("this key does not exist")

  // Check that the new state is correct
  expect(client.store.getState().draftValues).toEqual({
    // foo.baz is inserted
    "foo.baz": {
      version: null,
      value: "buz"
    },
    // foo.bar is updated to xyz
    "foo.bar": {
      version: "1234",
      value: "xyz"
    },
    // foo.ping is removed
    "foo.ping": {
      version: "5678",
      value: null
    }
  })

  // Check the call to changes()
  expect(client.changes()).toEqual([
    { type: "UPDATE", key: "value", value: "xyz", oldValue: "abc", path: "$[foo.bar].value", valueType: "String" },
    // Note that removing "foo.ping" is a remove of foo.ping.value then add of foo.ping.value
    { type: "REMOVE", key: "value", value: "pong", path: "$[foo.ping].value", valueType: "String" },
    { type: "ADD", key: "value", value: null, path: "$[foo.ping].value", valueType: null },
    { type: "ADD", key: "foo.baz", value: { version: null, value: "buz" }, path: "$", valueType: "Object" }
  ])
})
