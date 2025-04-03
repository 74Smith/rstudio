import { http, HttpResponse } from "msw"
import { setupServer } from "msw/node"
import { afterAll, afterEach, beforeAll, describe, expect, test, vitest } from "vitest"

import { MOCK_ERRORS, MOCK_SCHEMA, MOCK_VALUES } from "@/lib/mocks"
import { API, ApiClient, type ApiPath } from "./api_client"
import { BadRequestError, ConflictError, HttpError, UnauthorizedError } from "./errors"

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
    }).rejects.toThrowError(HttpError)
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
    }).rejects.toThrowError(HttpError)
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

  // validate should receive a 400 but still return the errors instead of rejecting
  test("on 400 error", async () => {
    server.use(
      http.post(API("validate"), () => {
        return HttpResponse.json(MOCK_ERRORS, { status: 400 })
      })
    )

    await expect(client.validateConfig({ key: "workbench" })).resolves.toEqual(MOCK_ERRORS)
  })

  test("on 500 error", async () => {
    server.use(
      http.post(API("validate"), () => {
        return HttpResponse.error()
      })
    )

    await expect(async () => {
      await client.validateConfig({ key: "workbench" })
    }).rejects.toThrowError(HttpError)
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

  test.each([
    { statusCode: 400, error: BadRequestError },
    { statusCode: 409, error: ConflictError }
  ])("on %s error", async ({ statusCode, error }) => {
    server.use(
      http.post(API("values"), () => {
        return HttpResponse.json(MOCK_ERRORS, { status: statusCode })
      })
    )

    // On validation errors still resolve
    await expect(async () => {
      await client.saveConfig(MOCK_VALUES)
    }).rejects.toThrowError(error)
  })

  test("on 500 error", async () => {
    server.use(
      http.post(API("values"), () => {
        return HttpResponse.error()
      })
    )

    await expect(async () => {
      await client.saveConfig({ key: "workbench" })
    }).rejects.toThrowError(HttpError)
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
    { path: "schema", url: "/api/dev/schema" },
    { path: "validate", url: "/api/dev/validate" },
    { path: "values", url: "/api/dev/values" }
  ])("$path resolves to $url", ({ path, url }) => {
    expect(API(path as ApiPath)).toEqual(url)
  })
})

describe("execute", () => {
  const server = setupServer()
  const onUnauthorized = vitest.fn()
  const client = new ApiClient({ onUnauthorized })

  beforeAll(() => {
    server.listen()
  })
  afterEach(() => {
    server.resetHandlers()
    onUnauthorized.mockReset()
  })
  afterAll(() => {
    server.close()
  })

  test("on 500 error", async () => {
    server.use(
      http.get("/path", () => {
        return HttpResponse.error()
      })
    )

    await expect(async () => {
      await client.execute("/path")
    }).rejects.toThrowError(HttpError)
  })

  test("on 403 error", async () => {
    server.use(
      http.get("/path", () => {
        return HttpResponse.json({}, { status: 403 })
      })
    )

    await expect(async () => {
      await client.execute("/path")
    }).rejects.toThrowError(UnauthorizedError)

    expect(client.onUnauthorized).toHaveBeenCalled()
  })

  test("on 400 error", async () => {
    server.use(
      http.get("/path", () => {
        return HttpResponse.json({}, { status: 400 })
      })
    )

    await expect(async () => {
      await client.execute("/path")
    }).rejects.toThrowError(BadRequestError)
  })

  test("on 30X redirect", async () => {
    server.use(
      http.get("/path", () => {
        return HttpResponse.redirect(new URL("http://www.example.com/"), 302)
      })
    )

    await expect(async () => {
      await client.execute("/path")
    }).rejects.toThrowError(UnauthorizedError)

    expect(client.onUnauthorized).toHaveBeenCalled()
  })

  test("on 200 success", async () => {
    server.use(
      http.get("/path", () => {
        return HttpResponse.json({ foo: "bar" }, { status: 200 })
      })
    )

    const result = await client.execute("/path")
    expect(result).toMatchObject({ foo: "bar" })

    expect(client.onUnauthorized).not.toHaveBeenCalled()
  })
})
