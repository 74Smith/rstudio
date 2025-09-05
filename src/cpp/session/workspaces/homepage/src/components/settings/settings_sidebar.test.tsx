import { createRootRoute, createRoute, createRouter, RouterProvider } from "@tanstack/react-router"
import userEvent from "@testing-library/user-event"
import { describe, expect, it } from "vitest"
import { SettingsSidebar } from "./settings_sidebar"
import { render } from "@/test/utils"

describe("SettingsSidebar component", () => {
  it("smoke test", async () => {
    const user = userEvent.setup()
    const root = createRootRoute()

    root.addChildren([
      createRoute({
        component: () => <div>Dummy index</div>,
        getParentRoute: () => root,
        path: "/settings"
      }),
      createRoute({
        component: () => <div>Dummy credentials</div>,
        getParentRoute: () => root,
        path: "/settings/credentials"
      })
    ])

    const router = createRouter({
      routeTree: root,
      defaultComponent: SettingsSidebar
    })

    const { findByRole } = render(<RouterProvider router={router} />)

    const general = await findByRole("link", { name: "General" })
    expect(general).toLinkTo("/settings")
    await user.click(general)
    expect(general.ariaCurrent).toBe("page")

    const credentials = await findByRole("link", { name: "Managed Credentials" })
    expect(credentials).toLinkTo("/settings/credentials")
    await user.click(credentials)
    expect(credentials.ariaCurrent).toBe("page")
  })
})
