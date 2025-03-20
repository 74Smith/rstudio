import { API, ApiClient, BadRequestError, Config, FieldSchema, HttpError, SectionSchema } from "@/lib/api"
import { MOCK_SCHEMA } from "@/lib/mocks"
import { store } from "@/lib/store"
import { DraftConfig, DraftField, DraftSection } from "@/lib/utils"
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

describe("fetchConfig", () => {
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
    const config = { key: "foo", fields: [{ key: "bar", value: "baz", version: "buz" }] }

    server.use(
      http.get(API("values"), () => {
        return HttpResponse.json(config)
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)

    const fooSchema: FieldSchema = {
      name: "bar",
      description: "Bar Field",
      type: "string"
    }
    const schema: SectionSchema = {
      key: "foo",
      name: "Foo Config",
      fields: [fooSchema]
    }
    store.setState({ schema })

    // Perform API call
    const values = await client.fetchValues()
    expect(values).toEqual(config)

    // Config is persisted
    expect(store.getState().lastFetchedConfig).toMatchObject(config)
    expect(store.getState().config).toMatchObject({
      cid: expect.any(String) as string,
      type: "section",
      key: "foo",
      fields: [{ type: "field", key: "bar", value: "baz", version: "buz" }]
    })
  })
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
      http.post(API("values"), () => {
        return HttpResponse.json(mockErrorResponse, { status: 400 })
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    const config: Config = { key: "workbench", fields: [{ key: "foo", value: "bar", version: "baz" }] }

    const fooSchema: FieldSchema = {
      name: "foo",
      description: "Foo Field",
      type: "string"
    }
    const schema: SectionSchema = {
      key: "workbench",
      name: "Workbench Config",
      fields: [fooSchema]
    }

    const draft: DraftConfig = {
      cid: expect.any(String) as string,
      type: "section",
      key: "workbench",
      fields: [
        {
          cid: expect.any(String) as string,
          type: "field",
          key: "foo",
          value: "bar",
          version: "baz",
          schema: fooSchema
        }
      ],
      schema
    }

    client.store.getState().setConfig(config, schema)

    expect(client.store.getState().lastFetchedConfig).toMatchObject(draft)
    expect(client.store.getState().config).toMatchObject(draft)

    // ConfigClient.save() fails
    await expect(async () => {
      await client.saveValues()
    }).rejects.toThrowError(new BadRequestError(mockErrorResponse))

    // The Config and Draft are not updated
    expect(client.store.getState().lastFetchedConfig).toMatchObject(draft)
    expect(client.store.getState().config).toMatchObject(draft)
  })

  test("onSuccess", async () => {
    server.use(
      http.post(API("values"), () => {
        return HttpResponse.json({ key: "workbench", fields: [{ key: "foo", value: "buz", version: "baz" }] })
      })
    )

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)
    const config: Config = { key: "workbench", fields: [{ key: "foo", value: "bar", version: "baz" }] }

    const fooSchema: FieldSchema = {
      name: "foo",
      description: "Foo Field",
      type: "string"
    }
    const schema: SectionSchema = {
      key: "workbench",
      name: "Workbench Config",
      fields: [fooSchema]
    }

    // Set schema as if it were fetched already
    client.store.setState({ schema })
    client.store.getState().setConfig(config, schema)

    // This is the expected DraftConfig
    const draft: DraftConfig = {
      cid: expect.any(String) as string,
      type: "section",
      key: "workbench",
      source: expect.anything() as DraftSection,
      fields: [
        {
          cid: expect.any(String) as string,
          type: "field",
          key: "foo",
          value: "bar",
          version: "baz",
          schema: fooSchema,
          source: expect.anything() as DraftField
        }
      ],
      sections: [],
      schema
    }
    expect(client.store.getState().lastFetchedConfig).toEqual(draft)
    expect(client.store.getState().config).toEqual(draft)

    // Mutate the draft
    const dirtyDraft: DraftConfig = {
      cid: expect.any(String) as string,
      type: "section",
      key: "workbench",
      fields: [
        {
          cid: expect.any(String) as string,
          type: "field",
          dirty: true,
          key: "foo",
          value: "buz",
          version: "baz",
          schema: fooSchema
        }
      ],
      schema
    }

    client.store.getState().setDraft(dirtyDraft)

    // Draft is updated, but not the latest Config
    expect(client.store.getState().lastFetchedConfig).toMatchObject(draft)
    expect(client.store.getState().config).toMatchObject(dirtyDraft)

    // ConfigClient.save() succeeds
    const returnValue = await client.saveValues()

    // Expected Draft on success will essentially be the DirtyDraft minus any dirty metadata.
    // It should be like they just refreshed the page and were starting from scratch.
    const dirtyDraftNoLongerDirty: DraftConfig = {
      cid: expect.any(String) as string,
      type: "section",
      key: "workbench",
      fields: [
        {
          cid: expect.any(String) as string,
          type: "field",
          key: "foo",
          value: "buz",
          version: "baz",
          schema: fooSchema
        }
      ],
      schema
    }

    // Return Value
    expect(returnValue).toMatchObject(dirtyDraftNoLongerDirty)

    // Store
    expect(client.store.getState().lastFetchedConfig).toMatchObject(dirtyDraftNoLongerDirty)
    expect(client.store.getState().config).toMatchObject(dirtyDraftNoLongerDirty)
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
