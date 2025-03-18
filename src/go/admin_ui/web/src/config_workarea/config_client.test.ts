import { API, ApiClient, BadRequestError, Config, HttpError, SectionSchema } from "@/lib/api"
import { MOCK_SCHEMA } from "@/lib/mocks"
import { store } from "@/lib/store"
import { DraftConfig, DraftField } from "@/lib/utils"
import { http, HttpResponse } from "msw"
import { setupServer } from "msw/node"
import { afterAll, afterEach, beforeAll, beforeEach, describe, expect, test } from "vitest"
import { ConfigClient } from "./config_client"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

test("getChanges() returns no changes if the values and draftValues are identical (no dirty keys)", () => {
  const apiClient = new ApiClient()
  const client = new ConfigClient(apiClient, store)

  const schema: SectionSchema = {
    key: "foo",
    name: "Foo Section",
    fields: [{ name: "bar", type: "string", default: "", description: "A string." }]
  }
  const lastFetchedConfig: Config = {
    key: "foo",
    fields: [
      {
        key: "bar",
        version: "34324",
        value: "ffdsdf"
      }
    ]
  }

  store.getState().setConfig(lastFetchedConfig, schema)

  expect(client.getChanges()).toEqual(new Map())
})

describe("fetchSchema", () => {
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
    server.use(
      http.get(API("schema"), () => {
        return HttpResponse.error()
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    await expect(async () => {
      await client.fetchSchema()
    }).rejects.toThrowError(new HttpError())
  })

  test("onSuccess", async () => {
    server.use(
      http.get(API("schema"), () => {
        return HttpResponse.json(MOCK_SCHEMA)
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)

    // Perform API call
    const schema = await client.fetchSchema()
    expect(schema).toEqual(MOCK_SCHEMA)

    // Schema is persisted
    expect(store.getState().schema).toEqual(MOCK_SCHEMA)
  })
})

describe.skip("fetchConfig", () => {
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
    server.use(
      http.get(API("values"), () => {
        return HttpResponse.error()
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    await expect(async () => {
      await client.fetchValues()
    }).rejects.toThrowError(new HttpError())
  })

  test("onSuccess", async () => {
    const config = { foo: { bar: { value: "baz", version: "buz" } } }

    server.use(
      http.get(API("values"), () => {
        return HttpResponse.json(config)
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)

    // Perform API call
    const schema = await client.fetchValues()
    expect(schema).toEqual(config)

    // Config is persisted
    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual([
      { type: "section", key: "foo", value: [{ type: "field", key: "bar", value: { value: "baz", version: "buz" } }] }
    ])
  })
})

describe.skip("saveValues", () => {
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
    const draft: DraftConfig = [
      {
        type: "section",
        key: "workbench",
        value: [{ type: "field", key: "foo", value: { value: "bar", version: "baz" } }]
      }
    ]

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
    // expect(client.store.getState().dirtyKeys).toEqual([])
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
    const draft: DraftConfig = [
      {
        type: "section",
        key: "workbench",
        value: [{ type: "field", key: "foo", value: { value: "bar", version: "baz" } }]
      }
    ]

    store.getState().setConfig(config)
    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(draft)

    // Mutate the draft
    const dirtyConfig: Config = { workbench: { foo: { value: "buz", version: "baz" } } }
    const dirtyDraft: DraftConfig = [
      {
        type: "section",
        key: "workbench",
        value: [{ type: "field", key: "foo", value: { value: "buz", version: "baz" } }]
      }
    ]

    store.getState().setDraft(dirtyDraft)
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
    // expect(client.store.getState().dirtyKeys).toEqual([])
  })
})

describe.skip("validateValues", () => {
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
      http.post(API("validate"), () => {
        return HttpResponse.json(mockErrorResponse, { status: 400 })
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    const config: Config = { workbench: { foo: { value: "bar", version: "baz" } } }
    const foo: DraftField = { type: "field", key: "foo", value: { value: "bar", version: "baz" } }
    const draft: DraftConfig = [{ type: "section", key: "workbench", value: [foo] }]

    store.getState().setConfig(config)

    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(draft)

    // ConfigClient.validateValues() fails
    await expect(async () => {
      await client.validateValues()
    }).rejects.toThrowError(new BadRequestError(mockErrorResponse))

    // The Config and Draft are not updated
    expect(client.store.getState().lastFetchedConfig).toEqual(config)
    expect(client.store.getState().config).toEqual(draft)
    // expect(client.store.getState().dirtyKeys).toEqual([])
  })

  test("onSuccess", async () => {
    server.use(
      http.post("/api/v1/validate", () => {
        return HttpResponse.json({ workbench: { foo: { value: "buz", version: "baz" } } })
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    const config: Config = { workbench: { foo: { value: "bar", version: "baz" } } }
    const foo: DraftField = { type: "field", key: "foo", value: { value: "bar", version: "baz" } }
    const draft: DraftConfig = [{ type: "section", key: "workbench", value: [foo] }]

    store.getState().setConfig(config)
    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(draft)

    // Mutate the draft
    const dirtyDraft: DraftConfig = [
      {
        type: "section",
        key: "workbench",
        value: [{ type: "field", key: "foo", value: { value: "buz", version: "baz" } }]
      }
    ]

    store.getState().setDraft(dirtyDraft)
    store.getState().setDirty(["workbench", "foo"], true)
    // expect(store.getState().dirtyKeys).toEqual([["workbench", "foo"]])

    // Draft is updated, but not the latest Config
    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(dirtyDraft)

    // ConfigClient.validate() succeeds
    await expect(client.validateValues()).resolves.toBeUndefined()

    // The store remains the same
    expect(store.getState().lastFetchedConfig).toEqual(config)
    expect(store.getState().config).toEqual(dirtyDraft)
    // expect(client.store.getState().dirtyKeys).toEqual([["workbench", "foo"]])
  })
})
