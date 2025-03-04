import { store } from "@/lib/store"
import { mapConfig } from "@/lib/utils"
import { beforeEach, expect, test } from "vitest"
import { ConfigClient } from "./config_client"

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
