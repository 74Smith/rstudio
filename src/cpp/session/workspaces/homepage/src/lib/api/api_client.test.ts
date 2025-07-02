import { http, HttpResponse } from "msw"
import { afterEach, describe, expect, test, vitest } from "vitest"

import { ApiClient } from "./api_client"
import { BadRequestError, HttpError, UnauthorizedError } from "./errors"
import { MOCK_API_MODEL, MOCK_MODEL } from "@/test/handlers"
import { server } from "@/test/server"

describe("ApiClient", () => {
  describe("execute", () => {
    const onUnauthorized = vitest.fn()
    const client = new ApiClient({ onUnauthorized })

    afterEach(() => {
      onUnauthorized.mockReset()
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

  describe("fetchModel", () => {
    test("on 500 error", async () => {
      server.use(
        http.get("/api/model", () => {
          return HttpResponse.error()
        })
      )

      await expect(async () => {
        const client = new ApiClient()
        await client.fetchModel()
      }).rejects.toThrowError(HttpError)
    })

    test("on success", async () => {
      // Mock API call to passthrough the given Config
      server.use(
        http.get("/api/model", () => {
          return HttpResponse.json(MOCK_API_MODEL)
        })
      )

      const client = new ApiClient()
      const response = await client.fetchModel()
      expect(response).toMatchObject(MOCK_MODEL)
    })
  })
})
