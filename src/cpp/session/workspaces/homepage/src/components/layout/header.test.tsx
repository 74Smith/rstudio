import { createRootRoute, createRouter, RouterProvider } from "@tanstack/react-router"
import userEvent from "@testing-library/user-event"
import { http, HttpResponse } from "msw"
import { describe, expect, it } from "vitest"
import { Header } from "./header"
import { render, screen } from "@/test/utils"
import { server } from "@/test/server"
import { MOCK_API_MODEL } from "@/test/handlers"

describe("Header", () => {
  it("renders correctly", async () => {
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json(MOCK_API_MODEL)
      })
    )

    const user = userEvent.setup()
    const root = createRootRoute()
    const router = createRouter({
      routeTree: root,
      defaultComponent: Header
    })

    const { findByRole } = render(<RouterProvider router={router} />)

    // Logo
    const home = await findByRole("link", { name: "Workbench projects" })
    expect(home.attributes.getNamedItem("href")?.value).toEqual("/projects")

    // Tabs
    const projects = await findByRole("link", { name: "Projects" })
    const jobs = await findByRole("link", { name: "Jobs" })
    expect(projects).toLinkTo("/projects")
    expect(jobs).toLinkTo("/jobs")

    // Dropdown
    const username = MOCK_API_MODEL.username
    const trigger = await findByRole("button", { name: username })
    await user.click(trigger)

    // Dropdown menu items
    const settings = await screen.findByRole("menuitem", { name: "Settings" })
    expect(settings).toLinkTo("/settings")
    // Sign out is actually a form submission button
    await screen.findByRole("menuitem", { name: "Sign Out" })
  })
})
