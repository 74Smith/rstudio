import { delay, http, HttpResponse } from "msw"
import { describe, expect, it } from "vitest"
import { SessionDetails, SessionDetailsDialog } from "./session_details"
import { LAUNCHER } from "@/lib/api"
import { MOCK_API_MODEL, MOCK_MODEL } from "@/test/handlers"
import { server } from "@/test/server"
import { render } from "@/test/utils"

describe("SessionDetails Component", () => {
  it("smoektest", () => {
    const session = MOCK_MODEL.sessions[0]
    render(<SessionDetails session={session} />)
  })
})

describe("SessionDetailsDialog Component", () => {
  it("smoektest", async () => {
    const sessionId = MOCK_API_MODEL.sessions[0].id
    const jobs: unknown[] = []

    server.use(http.get("/api/model", () => HttpResponse.json(MOCK_API_MODEL)))
    server.use(http.post(LAUNCHER("get_jobs"), () => HttpResponse.json({ jobs })))

    const { findByRole } = render(<SessionDetailsDialog sessionId={sessionId} open={true} />)

    const dialog = await findByRole("dialog")
    expect(dialog.getAttribute("data-state")).toEqual("open")
  })

  it("smoektest - loading", async () => {
    const sessionId = "mock"
    server.use(http.get("/api/model", () => delay("infinite")))
    server.use(http.post(LAUNCHER("get_jobs"), () => delay("infinite")))

    const { findByRole } = render(<SessionDetailsDialog sessionId={sessionId} open={true} />)

    // Dialog does not open
    await expect(findByRole("dialog")).rejects.toThrow()
  })
})
