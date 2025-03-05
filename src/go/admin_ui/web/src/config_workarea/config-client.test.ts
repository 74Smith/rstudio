import { ApiClient, BadRequestError, Config } from "@/lib/api"
import { store } from "@/lib/store"
import { ConfigNode, mapConfig } from "@/lib/utils"
import { http, HttpResponse } from "msw"
import { setupServer } from "msw/node"
import { afterAll, afterEach, beforeAll, beforeEach, describe, expect, test } from "vitest"
import { ConfigClient } from "./config_client"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

test("getChanges() returns no changes if the values and draftValues are identical", () => {
  const apiClient = new ApiClient()
  const client = new ConfigClient(apiClient, store)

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

describe("saveValues", () => {
  const server = setupServer()
  beforeAll(() => {
    server.listen()
  })
  afterEach(() => {
    server.resetHandlers()
  })
  afterAll(() => {
    server.close()
  })

  test("onError", async () => {
    const mockErrorResponse = {
      workbench: {
        foo: {
          value: "bar",
          version: "baz",
          errors: [
            {
              level: "error",
              message: "Invalid value."
            }
          ]
        }
      }
    }
    server.use(
      http.put("/api/v1/values", () => {
        return HttpResponse.json(mockErrorResponse, { status: 400 })
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    const config: Config = { workbench: { foo: { value: "bar", version: "baz" } } }
    const draft: ConfigNode[] = [["workbench", [["foo", { value: "bar", version: "baz" }]]]]

    store.getState().setConfig(config)

    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(draft)

    // ConfigClient.save() fails
    await expect(async () => {
      await client.saveValues()
    }).rejects.toThrowError(new BadRequestError(mockErrorResponse))

    // The Config and Draft are not updated
    expect(client.store.getState().lastFetchedConfig).toEqual(config)
    expect(client.store.getState().config).toEqual(draft)
    expect(client.store.getState().dirtyKeys).toEqual([])
  })

  test("onSuccess", async () => {
    server.use(
      http.put("/api/v1/values", () => {
        return HttpResponse.json({ workbench: { foo: { value: "buz", version: "baz" } } })
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    const config: Config = { workbench: { foo: { value: "bar", version: "baz" } } }
    const draft: ConfigNode[] = [["workbench", [["foo", { value: "bar", version: "baz" }]]]]

    store.getState().setConfig(config)
    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(draft)

    // Mutate the draft
    const dirtyConfig: Config = { workbench: { foo: { value: "buz", version: "baz" } } }
    const dirtyDraft: ConfigNode[] = [["workbench", [["foo", { value: "buz", version: "baz" }]]]]
    store.getState().setNodes(dirtyDraft)
    store.getState().setDirty(["workbench", "foo"], true)

    // Draft is updated, but not the latest Config
    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(dirtyDraft)

    // ConfigClient.save() succeeds
    await expect(client.saveValues()).resolves.toEqual(dirtyConfig)

    // Both the Config and Draft are updated
    expect(client.store.getState().lastFetchedConfig).toEqual(dirtyConfig)
    expect(client.store.getState().config).toEqual(dirtyDraft)

    // Dirty keys are reset
    expect(client.store.getState().dirtyKeys).toEqual([])
  })
})
