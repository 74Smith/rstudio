import { http, HttpResponse } from "msw"
import { createMiddleware } from "@mswjs/http-middleware"
import express from "express"
import { MOCK_SCHEMA, MOCK_VALUES } from "."

const handlers = [
  http.get("api/v1/schema", () => {
    return HttpResponse.json(MOCK_SCHEMA)
  }),
  http.get("api/v1/values", () => {
    return HttpResponse.json(MOCK_VALUES)
  }),
  http.put("api/v1/values", async ({ request }) => {
    return HttpResponse.json(await request.json())
  }),
  http.post("api/v1/validate", () => {
    return HttpResponse.json({})
  })
]

const app = express()

app.use(express.json())

app.use(createMiddleware(...handlers))

app.listen(3031)
