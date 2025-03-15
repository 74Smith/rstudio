import { http, HttpResponse } from "msw"
import { setupServer } from "msw/node"
import { afterAll, afterEach, beforeAll, describe, expect, test } from "vitest"
import { API, ApiClient, type ApiPath, BadRequestError, HttpError, sortErrors, ValidationError } from "./api"
import { MOCK_ERRORS, MOCK_SCHEMA, MOCK_VALUES } from "./mocks"

describe("error sorting", () => {
  test("empty array", () => {
    const errors: ValidationError[] = []
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([])
  })

  test("singular value array", () => {
    const errors: ValidationError[] = [
      {
        level: "error",
        message: "this is an error"
      }
    ]
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([errors[0]])
  })

  test("already in order array", () => {
    const errors: ValidationError[] = [
      {
        level: "error",
        message: "this is an error"
      },
      {
        level: "warning",
        message: "this is a warning"
      },
      {
        level: "info",
        message: "this is an info"
      }
    ]
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([errors[0], errors[1], errors[2]])
  })

  test("unsorted array", () => {
    const errors: ValidationError[] = [
      {
        level: "warning",
        message: "this is a warning"
      },
      {
        level: "error",
        message: "this is an error"
      },
      {
        level: "info",
        message: "this is an info"
      },
      {
        level: "error",
        message: "this is an second error"
      }
    ]
    const sorted = sortErrors(errors)
    expect(sorted).toEqual([errors[1], errors[3], errors[0], errors[2]])
  })
})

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
      http.put(API("values"), () => {
        return HttpResponse.json(MOCK_ERRORS, { status: 400 })
      })
    )

    await expect(async () => {
      await client.saveConfig({ workbench: {} })
    }).rejects.toThrowError(new BadRequestError(MOCK_ERRORS))
  })

  test("on 500 error", async () => {
    server.use(
      http.put(API("values"), () => {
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
      http.put(API("values"), () => {
        return HttpResponse.json(MOCK_VALUES)
      })
    )

    const response = await client.saveConfig(MOCK_VALUES)
    expect(response).toEqual(MOCK_VALUES)
  })
})

describe("API()", () => {
  test.each([
    { path: "schema", url: "/api/v1/schema" },
    { path: "validate", url: "/api/v1/validate" },
    { path: "values", url: "/api/v1/values" }
  ])("$path resolves to $url", ({ path, url }) => {
    expect(API(path as ApiPath)).toEqual(url)
  })
})
