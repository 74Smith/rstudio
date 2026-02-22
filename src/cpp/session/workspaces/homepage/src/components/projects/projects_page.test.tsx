import { describe, expect, test, vitest } from "vitest"
import { http, HttpResponse } from "msw"
import userEvent from "@testing-library/user-event"
import { ProjectsPage } from "./projects_page"
import { render, waitFor } from "@/test/utils"
import { server } from "@/test/server"
import { MOCK_GET_INFO } from "@/test/handlers"
import { createLauncherStore } from "@/launcher/launcher_store"
import { LauncherStoreContext } from "@/launcher/launcher_store_provider"

const model = {
  username: "brice",
  systemUsername: "brice",
  shared_projects: [],
  projects: [],
  notebooks: [],
  launcher_sessions: true,
  jobs: [],
  jobs_error: null,
  version: "2025.06.999-dev+999.pro9",
  commit: "96151a17d95fa8a1d79fd3042b7c03bcfdfe40fe", // pragma: allowlist secret
  build: "unknown",
  release_name: "Cucumberleaf Sunflower",
  copyright_year: "2025",
  debug_build: true,
  empty_project_id: "cfc78a31",
  workspaces_project_id: "3c286bd3",
  workbenches: ["RStudio", "JupyterLab", "VS Code", "Positron"],
  workbench_session_timeout_kill_hours: {
    "VS Code": 0.0,
    Positron: 0.0
  },
  sessions: [
    {
      url: "http://localhost:3040/s/5a7763c215e555575d934/",
      id: "5575d934",
      launch_parameters: {
        cluster: "Local",
        container_image: "",
        default_image: "",
        container_images: [],
        placement_constraints: [],
        queues: [],
        name: "RStudio Pro Session",
        resource_limits: [],
        resource_profile: ""
      },
      created: 1750864130131.0,
      activity_state: "running",
      last_state_updated: 1750864132621.0,
      label: "RStudio Pro Session",
      display_name: "RStudio Pro Session",
      status_detail: "",
      project: "5a7763c215e55",
      project_id: "3c215e55",
      running: true,
      working_dir: "/home/brice/example",
      executing: false,
      save_prompt_required: false,
      last_used: 1750864132674.0,
      r_version: "4.4.3",
      r_version_label: "",
      r_version_home: "/opt/R/4.4.3/lib/R",
      suspend_size: 0,
      workbench: "RStudio"
    }
  ],
  remaining_sessions: 2147483647,
  new_session_url: "http://localhost:3040/new_session",
  new_project_url: "http://localhost:3040/new_session?action=new_project",
  open_project_url: "http://localhost:3040/new_session?action=open_project",
  recently_published: [],
  timestamp: 1750865426901.0
}

describe("ProjectsPage", () => {
  test("when all rows are unselected, it should launch an orphaned session: https://github.com/rstudio/rstudio-pro/issues/8400", async () => {
    server.use(
      http.get("/api/model", () =>
        // This tests asserts that a new session is orphaned, so the `empty_project_id` is
        // important. A session must also exist for the Projects Table to render a row, and that
        // session must be part of a Project.
        HttpResponse.json(model)
      ),
      http.post("/api/launcher/get_info", () => {
        const result = structuredClone(MOCK_GET_INFO)
        result.workbenches["VS Code"].allow_insecure_context = true
        result.workbenches.Positron.allow_insecure_context = true
        return HttpResponse.json(result)
      })
    )

    const launcherStore = createLauncherStore()
    launcherStore.getState().setWorkbench("Positron")

    // Render the ProjectsPage component
    const { getByText, container } = render(
      <LauncherStoreContext.Provider value={launcherStore}>
        <ProjectsPage />
      </LauncherStoreContext.Provider>
    )

    // Wait for the table row with a checkbox to appear
    let checkbox!: Element
    await waitFor(() => {
      const rows = container.querySelectorAll("tbody tr")
      const row = rows.length > 0 ? rows[0] : undefined

      const cb = row?.querySelector('[role="checkbox"]')
      if (!cb) {
        throw new Error("Checkbox not found in the row")
      }
      checkbox = cb
    })

    // Select the row (outside waitFor to avoid repeated side effects on retry)
    await userEvent.click(checkbox)
    expect(checkbox.getAttribute("data-state")).toEqual("checked")

    // Click New Session
    const button = getByText("New Session")
    await userEvent.click(button)

    // Close the dialog
    await userEvent.keyboard("{Escape}")

    // Wait for the row to be unselected after the dialog closes
    await waitFor(() => {
      const rows = container.querySelectorAll("tbody tr")
      const row = rows.length > 0 ? rows[0] : undefined

      const cb = row?.querySelector('[role="checkbox"]')
      if (!cb) {
        throw new Error("Checkbox not found in the row")
      }

      expect(cb.getAttribute("data-state")).toEqual("unchecked")
    })

    // Click New Session again
    {
      const button = getByText("New Session")
      await userEvent.click(button)
    }

    {
      // Mock the new session URL and launch session requests.
      const newSessionUrlRequestBody = vitest.fn()
      server.use(
        http.post(
          "/api/new_session_url",
          async ({ request }) => {
            newSessionUrlRequestBody(await request.json())
            return HttpResponse.json({})
          },
          { once: true }
        ),
        http.post("/api/launcher/launch_session", () => HttpResponse.json({}), { once: true })
      )

      // Click Launch
      const button = getByText("Launch")
      await userEvent.click(button)

      // The new session URL request should be made with the empty project ID
      expect(newSessionUrlRequestBody).toHaveBeenCalledWith(
        expect.objectContaining({
          project_id: model.empty_project_id,
          workbench: "Positron",
          working_directory: "~"
        })
      )
    }
  })
})
