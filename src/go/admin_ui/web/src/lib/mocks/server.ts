import { http, HttpResponse } from "msw"
import { createMiddleware } from "@mswjs/http-middleware"
import express from "express"
import { MOCK_VALUES, MOCK_SCHEMA } from "."
import { API } from "../api"

const handlers = [
  http.get(API("schema"), () => {
    return HttpResponse.json(MOCK_SCHEMA)
  }),
  http.get(API("values"), () => {
    return HttpResponse.json(MOCK_VALUES)
  }),
  http.get(API("status"), () => {
    return HttpResponse.json({ launcher: "active", workbench: "active" })
  }),
  http.post(API("values"), async ({ request }) => {
    return HttpResponse.json(await request.json())
  }),
  http.post(API("validate"), () => {
    return HttpResponse.json(MOCK_VALUES)
  })
]

const app = express()

app.use(express.json())

app.use(createMiddleware(...handlers))

app.listen(3031)
