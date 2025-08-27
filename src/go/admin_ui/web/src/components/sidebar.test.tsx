import { MOCK_SCHEMA } from "@/lib/mocks"
import { render } from "@testing-library/react"
import { describe, expect, test } from "vitest"
import { Sidebar } from "./sidebar"
import { ConfigSchema } from "@/lib/api"
import {
  createMemoryHistory,
  createRootRoute,
  createRoute,
  createRouter,
  Outlet,
  RouterProvider
} from "@tanstack/react-router"

describe("sidebar", () => {
  test.each([
    { text: "Distributed Workloads", href: "/editor?key=workbench.distributedWorkloads" },
    { text: "Local", href: "/editor?key=workbench.distributedWorkloads.local" },
    { text: "Resource Limits", href: "/editor?key=workbench.distributedWorkloads.local.resourceLimits" },
    { text: "Resource Profiles", href: "/editor?key=workbench.distributedWorkloads.local.resourceProfiles" }
  ])("$text links to $href", async ({ text, href }) => {
    const root = createRootRoute({
      component: Outlet
    })

    const route = createRoute({
      getParentRoute: () => root,
      path: "/editor",
      component: () => {
        const schema = MOCK_SCHEMA
        return <Sidebar schema={schema} />
      }
    })

    root.addChildren([route])

    const router = createRouter({
      routeTree: root,
      history: createMemoryHistory({ initialEntries: ["/editor"] })
    })

    const { findByText } = render(<RouterProvider router={router} />)

    expect((await findByText(text)).getAttribute("href")).toEqual(href)
  })

  test("the sidebar does not render deeper than a multi-value section", async () => {
    const root = createRootRoute({
      component: Outlet
    })

    const route = createRoute({
      getParentRoute: () => root,
      path: "/editor",
      component: () => {
        const schema: ConfigSchema = {
          key: "root",
          name: "root",
          sections: [
            {
              name: "Schema",
              key: "main",
              sections: [
                {
                  name: "Foo",
                  key: "foo",
                  multiValued: true,
                  sections: [
                    {
                      name: "Bar",
                      key: "bar"
                    }
                  ]
                }
              ]
            }
          ]
        }
        return <Sidebar schema={schema} />
      }
    })

    root.addChildren([route])

    const router = createRouter({
      routeTree: root,
      history: createMemoryHistory({ initialEntries: ["/editor"] })
    })

    const { queryByText, findByText } = render(<RouterProvider router={router} />)

    await findByText("Schema")

    expect(queryByText("Foo")).toBeNull()
    expect(queryByText("Bar")).toBeNull()
  })
})
