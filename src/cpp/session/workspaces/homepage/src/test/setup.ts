import "@testing-library/jest-dom/vitest"
import { afterAll, afterEach, beforeAll, expect } from "vitest"
import { server } from "./server"
import { log } from "@/lib/logging"

beforeAll(() => {
  server.listen()
  log.level = "off"
})
afterEach(() => {
  server.resetHandlers()
})
afterAll(() => {
  server.close()
})

const toLinkTo = (received: HTMLElement, path: string) => {
  const pass = received.getAttribute("href") === path

  if (pass) {
    return {
      message: () => `expected element not to link to ${path}, but it does.`,
      pass: true
    }
  } else {
    return {
      message: () => `expected element to link to ${path}, but it links to ${received.getAttribute("href") ?? "null"}.`,
      pass: false
    }
  }
}

expect.extend({ toLinkTo })
