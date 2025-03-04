import { MOCK_SCHEMA } from "@/lib/mocks"
import { render } from "@testing-library/react"
import { createRoutesStub } from "react-router"
import { describe, expect, test } from "vitest"
import { Sidebar } from "./sidebar"

describe("sidebar", () => {
  test.each([
    { text: "Distributed Workloads", href: "/editor?key=workbench.distributedWorkloads" },
    { text: "Local", href: "/editor?key=workbench.distributedWorkloads.local" },
    { text: "Resource Limits", href: "/editor?key=workbench.distributedWorkloads.local.resourceLimits" },
    { text: "Resource Profiles", href: "/editor?key=workbench.distributedWorkloads.local.resourceProfiles" }
  ])("$text links to $href", ({ text, href }) => {
    const WRAPPER = () => {
      const schema = MOCK_SCHEMA
      return <Sidebar schema={schema} />
    }

    const Stub = createRoutesStub([
      {
        path: "/",
        Component: WRAPPER
      }
    ])
    const { getByText } = render(<Stub />)

    expect(getByText(text).getAttribute("href")).toEqual(href)
  })
})
