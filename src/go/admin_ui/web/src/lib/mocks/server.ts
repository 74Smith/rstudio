import { createMiddleware } from "@mswjs/http-middleware"
import express from "express"
import { http, HttpResponse } from "msw"
import { MOCK_SCHEMA, MOCK_VALUES } from "."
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
    // return HttpResponse.json(MOCK_ERRORS, { status: 400 })
    // return HttpResponse.json({}, { status: 500 })
  }),
  http.post(API("validate"), () => {
    return HttpResponse.json(MOCK_VALUES)
    // return HttpResponse.json(MOCK_ERRORS, { status: 400 })
    // return HttpResponse.json({}, { status: 500 })
  }),
  http.post(API("reload"), () => {
    return HttpResponse.json({})
    // return HttpResponse.json(MOCK_ERRORS, { status: 400 })
    // return HttpResponse.json({}, { status: 500 })
  })
]

const app = express()

app.use(express.json())

// Use this middleware to slow down the POST /validate and /values endpoints.
// This is helpful for testing these behaviors where there is latency (e.g. not
// localhost).
//
// app.use((req, res, next) => {
//   if (req.path === "/api/dev/validate" || (req.path === "/api/dev/values" && req.method === "POST")) {
//     setTimeout(next, 3_000)
//   } else {
//     next()
//   }
// })

app.use(createMiddleware(...handlers))

app.listen(3031)
