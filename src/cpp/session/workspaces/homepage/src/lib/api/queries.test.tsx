import { describe, expect, test, beforeEach } from "vitest"
import { http, HttpResponse } from "msw"
import { useAuditedJobs, useModel, useOAuthProviders, usePollingModel } from "./queries"
import { BadRequestError } from "./errors"
import { renderHook, waitFor } from "@/test/utils"

import { MOCK_API_MODEL, MOCK_MODEL, TEST_ACCOUNTS, TEST_INSTANCES } from "@/test/handlers"
import { server } from "@/test/server"

describe("useModel", () => {
  test("success", async () => {
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json(MOCK_API_MODEL)
      })
    )

    const { result } = renderHook(() => useModel())
    await waitFor(() => expect(result.current.isSuccess).toBe(true))
    expect(result.current.isPending).toBe(false)
    expect(result.current.data).toMatchObject(MOCK_MODEL)
  })

  test("error", async () => {
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json({}, { status: 400 })
      })
    )
    const { result } = renderHook(() => useModel())
    await waitFor(() => expect(result.current.isError).toBe(true))
    expect(result.current.isError).toBe(true)
    expect(result.current.error).toBeInstanceOf(BadRequestError)
  })
})

describe("usePollingModel", () => {
  test("success will keep polling new data", async () => {
    // This handler will return the mock with a timestamp that increments every time it is called.
    // We can use the count to verify that the polling is working correctly.
    server.use(
      ...[
        http.get("/api/model", function* () {
          const model = { ...MOCK_API_MODEL, timestamp: 0 }
          // we know this is always truthy, we want to loop indefinitely anyway
          // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
          while (true) {
            yield HttpResponse.json(model)
            model.timestamp++
          }
        })
      ]
    )

    const { result } = renderHook(() => usePollingModel())
    await waitFor(() => expect(result.current.data).toMatchObject({ timestamp: 0 }), { timeout: 10_000 })
    expect(result.current.isPending).toBe(false)
    expect(result.current.data).toMatchObject({ ...MOCK_MODEL, timestamp: 0 })
    await waitFor(() => expect(result.current.data).toMatchObject({ timestamp: 1 }), { timeout: 10_000 })
    expect(result.current.isPending).toBe(false)
    expect(result.current.data).toMatchObject({ ...MOCK_MODEL, timestamp: 1 })
  }, 60_000)

  test("retry logic on error", async () => {
    // Mock API to fail once and then succeed
    server.use(
      http.get(
        "/api/model",
        () => {
          return HttpResponse.json({}, { status: 400 })
        },
        { once: true }
      ),
      http.get("/api/model", () => {
        return HttpResponse.json(MOCK_API_MODEL)
      })
    )

    const { result } = renderHook(() => usePollingModel())

    // Call #1: Error
    await waitFor(() => expect(result.current.failureCount).toBe(1), { timeout: 10_000 })
    expect(result.current.isPending).toBe(true)
    expect(result.current.isError).toBe(false)
    expect(result.current.data).toBeUndefined()

    // Call #2: Success
    await waitFor(() => expect(result.current.isSuccess).toBe(true), { timeout: 10_000 })
    expect(result.current.isPending).toBe(false)
    expect(result.current.isError).toBe(false)
    expect(result.current.isSuccess).toBe(true)

    expect(result.current.data).toMatchObject(MOCK_MODEL)
  }, 60_000)
})

describe("useAuditedJobs", () => {
  describe("it returns a 404 when the feature is disabled", () => {
    beforeEach(() => {
      server.use(http.post("/api/server/get_completed_audited_jobs", () => HttpResponse.json({}, { status: 404 })))
    })

    test("it gracefully resolves to an empty list", async () => {
      // Render Hook
      const { result } = renderHook(() => useAuditedJobs())

      // Wait for response
      await waitFor(() => expect(result.current.data).toBeDefined())

      // Assertions
      expect(result.current.data).toEqual({ pages: [[]], pageParams: [0] })
      expect(result.current.isPending).toBe(false)
      expect(result.current.isError).toBe(false)
    })
  })
})

describe("useOAuthIntegrations", () => {
  test("combines databricks, snowflake, and custom oauth into one list without duplicates", async () => {
    server.use(
      http.post("/api/server/oauth_integrations", () =>
        HttpResponse.json({
          result: true,
          providers: [
            {
              type: "custom",
              integrations: [
                {
                  type: "custom",
                  name: "github",
                  display_name: "GitHub",
                  client_id: "Ov1233456789abcdefgh",
                  client_secret: "abcdef0123456789",
                  auth_url: "https://github.com/login/oauth/authorize",
                  token_url: "https://github.com/login/oauth/access_token",
                  authenticated: false,
                  scopes: ["user"]
                }
              ]
            }
          ]
        })
      ),
      http.post("/api/server/databricks_instances", () =>
        HttpResponse.json({
          result: true,
          instances: TEST_INSTANCES()
        })
      ),
      http.post("/api/server/snowflake_accounts", () =>
        HttpResponse.json({
          result: true,
          accounts: TEST_ACCOUNTS()
        })
      )
    )
    // Render Hook
    const { result } = renderHook(() => useOAuthProviders())

    // Wait for response
    await waitFor(() => expect(result.current.data).toBeDefined())

    // Assertions
    expect(result.current.data).toEqual(
      new Map([
        [
          "custom",
          {
            type: "custom",
            integrations: [
              {
                type: "custom",
                name: "github",
                display_name: "GitHub",
                client_id: "Ov1233456789abcdefgh",
                client_secret: "abcdef0123456789",
                auth_url: "https://github.com/login/oauth/authorize",
                token_url: "https://github.com/login/oauth/access_token",
                authenticated: false,
                scopes: ["user"]
              }
            ]
          }
        ],
        [
          "databricks",
          {
            type: "databricks",
            integrations: TEST_INSTANCES()
          }
        ],
        [
          "snowflake",
          {
            type: "snowflake",
            integrations: TEST_ACCOUNTS()
          }
        ]
      ])
    )
  })
  test("combines databricks, snowflake, and custom oauth into one list. De-dupes entries by client_id", async () => {
    server.use(
      http.post("/api/server/oauth_integrations", () =>
        HttpResponse.json({
          result: true,
          providers: [
            {
              type: "databricks",
              integrations: TEST_INSTANCES()
            },
            {
              type: "snowflake",
              integrations: TEST_ACCOUNTS()
            },
            {
              type: "custom",
              integrations: [
                {
                  type: "custom",
                  name: "github",
                  display_name: "GitHub",
                  client_id: "Ov1233456789abcdefgh",
                  client_secret: "abcdef0123456789",
                  auth_url: "https://github.com/login/oauth/authorize",
                  token_url: "https://github.com/login/oauth/access_token",
                  authenticated: false,
                  scopes: ["user"]
                }
              ]
            }
          ]
        })
      ),
      http.post("/api/server/databricks_instances", () =>
        HttpResponse.json({
          result: true,
          instances: TEST_INSTANCES()
        })
      ),
      http.post("/api/server/snowflake_accounts", () =>
        HttpResponse.json({
          result: true,
          accounts: TEST_ACCOUNTS()
        })
      )
    )
    // Render Hook
    const { result } = renderHook(() => useOAuthProviders())

    // Wait for response
    await waitFor(() => expect(result.current.data).toBeDefined())

    // Assertions
    expect(result.current.data).toEqual(
      new Map([
        [
          "databricks",
          {
            error: undefined,
            type: "databricks",
            integrations: TEST_INSTANCES()
          }
        ],
        [
          "snowflake",
          {
            error: undefined,
            type: "snowflake",
            integrations: TEST_ACCOUNTS()
          }
        ],
        [
          "custom",
          {
            error: undefined,
            type: "custom",
            integrations: [
              {
                type: "custom",
                name: "github",
                display_name: "GitHub",
                client_id: "Ov1233456789abcdefgh",
                client_secret: "abcdef0123456789",
                auth_url: "https://github.com/login/oauth/authorize",
                token_url: "https://github.com/login/oauth/access_token",
                authenticated: false,
                scopes: ["user"]
              }
            ]
          }
        ]
      ])
    )
  })
})
