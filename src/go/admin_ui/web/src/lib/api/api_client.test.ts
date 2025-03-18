import { http, HttpResponse } from "msw"
import { setupServer } from "msw/node"
import { afterAll, afterEach, beforeAll, describe, expect, test } from "vitest"

import { MOCK_ERRORS, MOCK_SCHEMA, MOCK_VALUES } from "@/lib/mocks"
import { API, ApiClient, type ApiPath } from "./api_client"
import { BadRequestError, HttpError } from "./errors"

describe("fetchSchema", () => {
  const server = setupServer()
  const client = new ApiClient()

  beforeAll(() => {
    server.listen()
  })
  afterEach(() => {
    server.resetHandlers()
  })
  afterAll(() => {
    server.close()
  })

  test("on 500 error", async () => {
    server.use(
      http.get(API("schema"), () => {
        return HttpResponse.error()
      })
    )

    await expect(async () => {
      await client.fetchSchema()
    }).rejects.toThrowError(new HttpError())
  })

  test("on success", async () => {
    // Mock API call to passthrough the given Config
    server.use(
      http.get(API("schema"), () => {
        return HttpResponse.json(MOCK_SCHEMA)
      })
    )

    const response = await client.fetchSchema()
    expect(response).toEqual(MOCK_SCHEMA)
  })
})

describe("fetchConfig", () => {
  const server = setupServer()
  const client = new ApiClient()

  beforeAll(() => {
    server.listen()
  })
  afterEach(() => {
    server.resetHandlers()
  })
  afterAll(() => {
    server.close()
  })

  test("on 500 error", async () => {
    server.use(
      http.get(API("values"), () => {
        return HttpResponse.error()
      })
    )

    await expect(async () => {
      await client.fetchConfig()
    }).rejects.toThrowError(new HttpError())
  })

  test("on success", async () => {
    // Mock API call to passthrough the given Config
    server.use(
      http.get(API("values"), () => {
        return HttpResponse.json(MOCK_VALUES)
      })
    )

    const response = await client.fetchConfig()
    expect(response).toEqual(MOCK_VALUES)
  })
})

describe("validateConfig", () => {
  const server = setupServer()
  const client = new ApiClient()

  beforeAll(() => {
    server.listen()
  })
  afterEach(() => {
    server.resetHandlers()
  })
  afterAll(() => {
    server.close()
  })

  test("on 400 error", async () => {
    server.use(
      http.post(API("validate"), () => {
        return HttpResponse.json(MOCK_ERRORS, { status: 400 })
      })
    )

    await expect(async () => {
      await client.validateConfig({ workbench: {} })
    }).rejects.toThrowError(new BadRequestError(MOCK_ERRORS))
  })

  test("on 500 error", async () => {
    server.use(
      http.post(API("validate"), () => {
        return HttpResponse.error()
      })
    )

    await expect(async () => {
      await client.validateConfig({ workbench: {} })
    }).rejects.toThrowError(new HttpError())
  })

  test("on success", async () => {
    // Mock API call to passthrough the given Config
    server.use(
      http.post(API("validate"), () => {
        return HttpResponse.json(MOCK_VALUES)
      })
    )

    await client.validateConfig(MOCK_VALUES)
  })
})

describe("saveConfig", () => {
  const server = setupServer()
  const client = new ApiClient()

  beforeAll(() => {
    server.listen()
  })
  afterEach(() => {
    server.resetHandlers()
  })
  afterAll(() => {
    server.close()
  })

  test("on 400 error", async () => {
    server.use(
      http.post(API("values"), () => {
        return HttpResponse.json(MOCK_ERRORS, { status: 400 })
      })
    )

    await expect(async () => {
      await client.saveConfig({ workbench: {} })
    }).rejects.toThrowError(new BadRequestError(MOCK_ERRORS))
  })

  test("on 500 error", async () => {
    server.use(
      http.post(API("values"), () => {
        return HttpResponse.error()
      })
    )

    await expect(async () => {
      await client.saveConfig({ workbench: {} })
    }).rejects.toThrowError(new HttpError())
  })

  test("on success", async () => {
    // Mock API call to passthrough the given Config
    server.use(
      http.post(API("values"), () => {
        return HttpResponse.json(MOCK_VALUES)
      })
    )

    const response = await client.saveConfig(MOCK_VALUES)
    expect(response).toEqual(MOCK_VALUES)
  })
})

describe("API()", () => {
  test.each([
    { path: "schema", url: "/api/config/v1/schema" },
    { path: "validate", url: "/api/config/v1/validate" },
    { path: "values", url: "/api/config/v1/values" }
  ])("$path resolves to $url", ({ path, url }) => {
    expect(API(path as ApiPath)).toEqual(url)
  })
})
