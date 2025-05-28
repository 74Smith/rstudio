import { renderHook, waitFor } from "@/test/utils"
import { describe, expect, test } from "vitest"
import { useModel } from "./queries"

import { server } from "@/test/server"
import { http, HttpResponse } from "msw"
import { BadRequestError } from "./errors"

describe("useModel", () => {
  test("success", async () => {
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json({ username: "alice" })
      })
    )

    const { result } = renderHook(() => useModel())
    await waitFor(() => expect(result.current.isSuccess).toBe(true))
    expect(result.current.isPending).toBe(false)
    expect(result.current.data).toEqual({ username: "alice" })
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
