import { API, ApiClient, Config, FieldSchema, HttpError, Section, SectionSchema, ValidationError } from "@/lib/api"
import { MOCK_SCHEMA } from "@/lib/mocks"
import { findErrorNodes, store } from "@/lib/store"
import { DraftConfig, DraftField, DraftSection, findDraftField, mapSection } from "@/lib/utils"
import { http, HttpResponse } from "msw"
import { setupServer } from "msw/node"
import { afterAll, afterEach, beforeAll, beforeEach, describe, expect, test } from "vitest"
import { ConfigClient, getChanges } from "./config_client"

// Reset store between each test. This is important because the store is a
// singleton and we need to make sure that each test starts with a clean state.
beforeEach(() => {
  store.getState().reset()
})

test("getChanges() returns no changes if the values and draftValues are identical (no dirty keys)", () => {
  const schema: SectionSchema = {
    key: "foo",
    name: "Foo Section",
    fields: [{ name: "bar", type: "string", default: "", description: "A string." }]
  }
  const config: Config = {
    key: "foo",
    fields: [
      {
        key: "bar",
        version: "34324",
        value: "ffdsdf"
      }
    ]
  }

  const draft = mapSection(config, schema)
  expect(getChanges(draft)).toEqual(new Map())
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
    }).rejects.toThrowError(HttpError)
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
    }).rejects.toThrowError(HttpError)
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
      type: "string",
      default: null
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
    expect(store.getState().config).toMatchObject({
      cid: expect.any(String) as string,
      type: "section",
      key: "foo",
      fields: [
        {
          cid: expect.any(String) as string,
          type: "field",
          key: "bar",
          value: "baz",
          version: "buz"
        }
      ]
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
    const mockErrorResponse: Config = {
      key: "workbench",
      fields: [
        {
          key: "foo",
          value: "bar",
          version: "baz",
          errors: [
            {
              type: "constraint",
              level: "error",
              message: "Invalid value."
            }
          ]
        }
      ]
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
      type: "string",
      default: null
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
          schema: fooSchema,
          errors: []
        }
      ],
      errors: [],
      schema
    }

    client.store.getState().setConfig(config, schema)

    expect(client.store.getState().config).toMatchObject(draft)

    await client.saveValues()

    // The draft now has errors hanging off it.
    const expected = {
      cid: expect.any(String) as string,
      key: "workbench",
      type: "section",
      fields: [
        {
          cid: expect.any(String) as string,
          type: "field",
          key: "foo",
          value: "bar",
          version: "baz",
          // These are the errors that match from the mock API response
          errors: [{ level: "error", message: "Invalid value.", type: "constraint" }]
        }
      ]
    }
    expect(client.store.getState().config).toMatchObject(expected)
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
      type: "string",
      default: null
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
      dirty: false,
      source: expect.anything() as DraftSection,
      fields: [
        {
          cid: expect.any(String) as string,
          parent: expect.any(Function) as () => DraftSection,
          type: "field",
          key: "foo",
          value: "bar",
          version: "baz",
          schema: fooSchema,
          dirty: false,
          source: expect.anything() as DraftField,
          errors: []
        }
      ],
      errors: [],
      sections: [],
      schema
    }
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
          schema: fooSchema,
          errors: []
        }
      ],
      errors: [],
      schema
    }

    client.store.getState().setDraft(dirtyDraft)

    // Draft is updated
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
          schema: fooSchema,
          errors: []
        }
      ],
      errors: [],
      schema
    }

    // Return Value
    expect(returnValue).toMatchObject(dirtyDraftNoLongerDirty)

    // On success, draft is updated
    expect(client.store.getState().config).toMatchObject(dirtyDraftNoLongerDirty)
  })
})

describe("validateValues", () => {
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
    const mockErrorResponse: Config = {
      key: "workbench",
      sections: [
        {
          key: "foo",
          fields: [
            {
              key: "bar",
              value: "00f",
              version: "0x1234",
              errors: [
                {
                  level: "error",
                  message: "Invalid value.",
                  type: "constraint"
                }
              ]
            }
          ]
        }
      ]
    }
    server.use(
      http.post(API("validate"), () => {
        return HttpResponse.json(mockErrorResponse)
      })
    )

    const barFieldSchema: FieldSchema = {
      name: "bar",
      description: "Bar Field",
      type: "string",
      default: null
    }
    const fooSectionSchema: SectionSchema = {
      key: "foo",
      name: "Foo Section",
      fields: [barFieldSchema]
    }
    const rootSchema: SectionSchema = {
      key: "workbench",
      name: "Workbench",
      sections: [fooSectionSchema]
    }

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)

    const removeErrs = (section: Section): Section => {
      const newSection = {
        ...section,
        fields: section.fields?.map((field) => {
          const newField = {
            ...field
          }
          if (newField.errors) {
            delete newField.errors
          }
          return newField
        }),
        sections: section.sections?.map(removeErrs)
      }
      if (newSection.errors) {
        delete newSection.errors
      }
      return newSection
    }

    store.getState().setSchema(rootSchema)
    store.getState().setConfig(removeErrs(mockErrorResponse), rootSchema)

    const errorPath = ["workbench", "foo", "bar"]
    const beforeErrors = findDraftField(client.store.getState().config, errorPath)
    if (!beforeErrors) {
      throw new Error("beforeErrors is undefined")
    }
    // make some arbitrary changes to the metadata to check with equality later
    beforeErrors.key = ""
    beforeErrors.rename = "bar"
    beforeErrors.dirty = true
    beforeErrors.remove = true

    // ConfigClient.validateValues() returns the new state
    await expect(client.validateValues()).resolves.toBeDefined()

    const allErrors = findErrorNodes(client.store.getState().config)
    expect(allErrors.length).toBe(1)

    // check that the error node retained its metadata after merging
    expect(allErrors[0]).toMatchObject({ ...beforeErrors, errors: expect.any(Array) as ValidationError[] })
    expect(allErrors[0].errors).toMatchObject([{ level: "error", message: "Invalid value." }])
    expect(allErrors[0].key).toBe("")
    expect(allErrors[0].rename).toBe("bar")
    expect(allErrors[0].dirty).toBe(true)
    expect(allErrors[0].remove).toBe(true)
  })

  test("onSuccess", async () => {
    const mockResponse: Config = {
      key: "workbench",
      sections: [
        {
          key: "foo",
          fields: [
            {
              key: "bar",
              value: "00f",
              version: "0x1234"
            }
          ]
        }
      ]
    }
    server.use(
      http.post(API("validate"), () => {
        return HttpResponse.json(mockResponse)
      })
    )

    const barFieldSchema: FieldSchema = {
      name: "bar",
      description: "Bar Field",
      type: "string",
      default: ""
    }
    const fooSectionSchema: SectionSchema = {
      key: "foo",
      name: "Foo Section",
      fields: [barFieldSchema]
    }
    const rootSchema: SectionSchema = {
      key: "workbench",
      name: "Workbench",
      sections: [fooSectionSchema]
    }

    // Setup
    const apiClient = new ApiClient()
    const client = new ConfigClient(apiClient, store)

    store.getState().setSchema(rootSchema)
    store.getState().setConfig(mockResponse, rootSchema)

    // ConfigClient.validateValues() returns the new state
    await expect(client.validateValues()).resolves.toBeDefined()

    const allErrors = findErrorNodes(client.store.getState().config)
    expect(allErrors.length).toEqual(0)
  })
})
