/*
 * header_homepage_switching.test.tsx
 *
 * Tests for homepage switching functionality in the new homepage header
 *
 * Copyright (C) 2025 by Posit Software, PBC
 */

import { createRootRoute, createRouter, RouterProvider } from "@tanstack/react-router"
import userEvent from "@testing-library/user-event"
import { http, HttpResponse } from "msw"
import { describe, expect, it, beforeEach } from "vitest"
import { Header } from "./header"
import { render, screen } from "@/test/utils"
import { server } from "@/test/server"
import { MOCK_API_MODEL } from "@/test/handlers"

describe("Header Dropdown Menu", () => {
  beforeEach(() => {
    // Setup MSW server
    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json(MOCK_API_MODEL)
      })
    )
  })

  it("should not show 'Switch to legacy homepage' option in dropdown (should be in settings page only)", async () => {
    const user = userEvent.setup()
    const root = createRootRoute()
    const router = createRouter({
      routeTree: root,
      defaultComponent: Header
    })

    render(<RouterProvider router={router} />)

    // Click on user dropdown to open menu
    const userButton = await screen.findByRole("button", { name: MOCK_API_MODEL.username })
    await user.click(userButton)

    // Should NOT see "Switch to legacy homepage" option in dropdown
    const switchOption = screen.queryByText("Switch to legacy homepage")
    expect(switchOption).not.toBeInTheDocument()
  })

  it("should always show Settings and Sign Out options", async () => {
    const user = userEvent.setup()
    const root = createRootRoute()
    const router = createRouter({
      routeTree: root,
      defaultComponent: Header
    })

    render(<RouterProvider router={router} />)

    // Click on user dropdown to open menu
    const userButton = await screen.findByRole("button", { name: MOCK_API_MODEL.username })
    await user.click(userButton)

    // Should always see Settings and Sign Out options
    const settingsOption = await screen.findByRole("menuitem", { name: "Settings" })
    const signOutOption = await screen.findByRole("menuitem", { name: "Sign Out" })

    expect(settingsOption).toBeInTheDocument()
    expect(signOutOption).toBeInTheDocument()
  })

  it("should have Settings link that navigates to settings page", async () => {
    const user = userEvent.setup()
    const root = createRootRoute()
    const router = createRouter({
      routeTree: root,
      defaultComponent: Header
    })

    render(<RouterProvider router={router} />)

    // Click on user dropdown to open menu
    const userButton = await screen.findByRole("button", { name: MOCK_API_MODEL.username })
    await user.click(userButton)

    // Settings should be a link to /settings
    const settingsOption = screen.getByRole("menuitem", { name: "Settings" })
    expect(settingsOption.closest("a")).toHaveAttribute("href", "/settings")
  })
})
