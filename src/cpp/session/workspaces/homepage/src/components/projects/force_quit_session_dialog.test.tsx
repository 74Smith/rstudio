import userEvent from "@testing-library/user-event"
import { http, HttpResponse } from "msw"
import { Toaster } from "sonner"
import { describe, expect, it } from "vitest"
import { ForceQuitSessionDialog } from "./force_quit_session_dialog"
import { render, waitFor } from "@/test/utils"
import { server } from "@/test/server"
import type { ZodSession } from "@/lib/api/schemas"

describe("ForceQuitSessionDialog", () => {
  const session: ZodSession = {
    id: "session-1",
    display_name: "Session 1",
    url: "http://example.com",
    running: false,
    executing: false,
    save_prompt_required: false,
    working_dir: "",
    created: 0,
    pending: false,
    jobs: []
  }

  it("smoke test", async () => {
    const session: ZodSession = {
      id: "session-1",
      display_name: "Session 1",
      url: "http://example.com",
      running: false,
      executing: false,
      save_prompt_required: false,
      working_dir: "",
      created: 0,
      pending: false,
      jobs: []
    }
    const { getByText } = render(<ForceQuitSessionDialog session={session} defaultOpen={true} />)

    const title = getByText("Force Quit", { selector: "h2 > strong" })
    const description = getByText("Forcefully quit an unresponsive session")
    const body = getByText("This operation is destructive and may result in an unpredictable state. Use with caution.")

    expect(title).toBeDefined()
    expect(description).toBeDefined()
    expect(body).toBeDefined()
  })

  it("clicking cancel", async () => {
    const { getByRole, getByText } = render(<ForceQuitSessionDialog session={session} defaultOpen={false} />)

    // Dialog Trigger
    const trigger = getByRole("button", { name: "Force quit" })
    expect(trigger.dataset).toMatchObject({ slot: "dialog-trigger", state: "closed" })

    // Open the dialog
    await userEvent.click(trigger)
    expect(trigger.dataset).toMatchObject({ state: "open" })

    // Button inside the dialog
    const button = getByText("Cancel", { selector: "button" })

    await userEvent.click(button)

    // Dialog closes
    await waitFor(() => {
      expect(trigger.dataset).toMatchObject({ state: "closed" })
    })
  })

  it("clicking submit", async () => {
    // Mock Request
    server.use(http.get("/api/kill_sessions", async () => HttpResponse.json({})))

    // Render
    const { getByRole, getByText, queryByRole } = render(
      <ForceQuitSessionDialog session={session} defaultOpen={false} />
    )

    // Dialog Trigger
    const trigger = getByRole("button", { name: "Force quit" })
    expect(trigger.dataset).toMatchObject({ slot: "dialog-trigger", state: "closed" })

    // Open the dialog
    await userEvent.click(trigger)
    expect(trigger.dataset).toMatchObject({ state: "open" })

    // Button inside the dialog
    const submit = getByText("Force Quit", { selector: "button" })

    // Loading indicator should not be visible
    expect(queryByRole("progressbar")).toBeNull()
    await userEvent.click(submit)

    // Loading indicator should be visible
    expect(queryByRole("progressbar")).not.toBeNull()

    // Eventually it completes and the loading indicator goes away
    await waitFor(() => {
      expect(queryByRole("progressbar")).toBeNull()
    })

    // Dialog closes
    expect(trigger.dataset).toMatchObject({ state: "closed" })
  })

  it("clicking submit on error", async () => {
    // Mock Request
    server.use(http.get("/api/kill_sessions", async () => HttpResponse.error()))

    // Render
    const { getByRole, getByText, queryByText } = render(
      <div>
        <Toaster />
        <ForceQuitSessionDialog session={session} defaultOpen={false} />
      </div>
    )

    // Dialog Trigger
    const trigger = getByRole("button", { name: "Force quit" })
    expect(trigger.dataset).toMatchObject({ slot: "dialog-trigger", state: "closed" })

    // Open the dialog
    await userEvent.click(trigger)
    expect(trigger.dataset).toMatchObject({ state: "open" })

    // Click the submit button
    const submit = getByText("Force Quit", { selector: "button" })
    await userEvent.click(submit)

    // Error toast is shown and dialog remains open
    expect(queryByText("Failed to force quit session")).not.toBeNull()
    expect(queryByText("There was an unexpected error attempting to force quit the session.")).not.toBeNull()
    expect(trigger.dataset).toMatchObject({ state: "open" })
  })
})
