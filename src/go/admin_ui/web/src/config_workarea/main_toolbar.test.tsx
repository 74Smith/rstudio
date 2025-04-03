import { beforeEach, describe, expect, test, vitest } from "vitest"
import { MainToolbar } from "./main_toolbar.tsx"
import { act, render } from "@testing-library/react"
import { Client } from "@/lib/client"
import { store } from "@/lib/store"
import { ClientProvider } from "@/client_provider"
import { ApiClient } from "@/lib/api"
import userEvent from "@testing-library/user-event"
import { buildField, buildSection } from "@/lib/utils"
import { QueryClient, QueryClientProvider } from "@tanstack/react-query"

beforeEach(() => {
  store.getState().reset()
})

const queryClient = new QueryClient()

test("buttons disabled when no changes", () => {
  const client = new Client(new ApiClient(), store)

  const output = render(
    <QueryClientProvider client={queryClient}>
      <ClientProvider value={client}>
        <MainToolbar previewingChanges />
      </ClientProvider>
    </QueryClientProvider>
  )

  const previewButton = output.getByLabelText("validate and save changes to server")

  expect(previewButton.getAttribute("disabled")).not.toBeNull()
})

test("buttons enabled when there are changes", () => {
  const client = new Client(new ApiClient(), store)
  client.configClient.store
    .getState()
    .setDraft(buildSection({ key: "mock", dirty: true, schema: { name: "Mock Section", key: "mock" } }))

  const output = render(
    <QueryClientProvider client={queryClient}>
      <ClientProvider value={client}>
        <MainToolbar previewingChanges />
      </ClientProvider>
    </QueryClientProvider>
  )

  const previewButton = output.getByLabelText("validate and save changes to server")

  expect(previewButton.getAttribute("disabled")).toBeNull()
})

describe("buttons behavior when there are any errors in the draft", () => {
  test(`error level is "error" on a section`, () => {
    const client = new Client(new ApiClient(), store)
    client.configClient.store.getState().setDraft(
      buildSection({
        key: "mock",
        dirty: true,
        schema: { name: "Mock Section", key: "mock" },
        errors: [{ type: "any", message: "this is an error", level: "error" }]
      })
    )

    const output = render(
      <QueryClientProvider client={queryClient}>
        <ClientProvider value={client}>
          <MainToolbar previewingChanges />
        </ClientProvider>
      </QueryClientProvider>
    )

    const previewButton = output.getByLabelText("validate and save changes to server")

    expect(previewButton.getAttribute("disabled")).not.toBeNull()
  })
  test(`error level is "error" on a field in a section`, () => {
    const client = new Client(new ApiClient(), store)
    client.configClient.store.getState().setDraft(
      buildSection({
        key: "mock",
        dirty: true,
        schema: { name: "Mock Section", key: "mock" },
        fields: [
          buildField({
            errors: [{ type: "any", message: "this is an error", level: "error" }],
            value: 0,
            key: "",
            version: null,
            schema: { name: "mock-field", description: "mock", default: 0, type: "int" }
          })
        ]
      })
    )

    const output = render(
      <QueryClientProvider client={queryClient}>
        <ClientProvider value={client}>
          <MainToolbar previewingChanges />
        </ClientProvider>
      </QueryClientProvider>
    )

    const previewButton = output.getByLabelText("validate and save changes to server")

    expect(previewButton.getAttribute("disabled")).not.toBeNull()
  })
  test(`error level is NOT "error" on a section`, () => {
    const client = new Client(new ApiClient(), store)
    client.configClient.store.getState().setDraft(
      buildSection({
        key: "mock",
        dirty: true,
        schema: { name: "Mock Section", key: "mock" },
        errors: [{ type: "any", message: "this is an info", level: "info" }]
      })
    )

    const output = render(
      <QueryClientProvider client={queryClient}>
        <ClientProvider value={client}>
          <MainToolbar previewingChanges />
        </ClientProvider>
      </QueryClientProvider>
    )

    const previewButton = output.getByLabelText("validate and save changes to server")

    expect(previewButton.getAttribute("disabled")).toBeNull()
  })
  test(`error level is NOT "error" on a field in a section`, () => {
    const client = new Client(new ApiClient(), store)
    client.configClient.store.getState().setDraft(
      buildSection({
        key: "mock",
        dirty: true,
        schema: { name: "Mock Section", key: "mock" },
        fields: [
          buildField({
            errors: [{ type: "any", message: "this is a warning", level: "warning" }],
            value: 0,
            key: "",
            version: null,
            schema: { name: "mock-field", description: "mock", default: 0, type: "int" }
          })
        ]
      })
    )

    const output = render(
      <QueryClientProvider client={queryClient}>
        <ClientProvider value={client}>
          <MainToolbar previewingChanges />
        </ClientProvider>
      </QueryClientProvider>
    )

    const previewButton = output.getByLabelText("validate and save changes to server")

    expect(previewButton.getAttribute("disabled")).toBeNull()
  })
})

test("preview button toggles preview mode", async () => {
  const client = new Client(new ApiClient(), store)
  client.configClient.store
    .getState()
    .setDraft(buildSection({ key: "mock", dirty: true, schema: { name: "Mock Section", key: "mock" } }))

  const onPreview = vitest.fn()

  const output = render(
    <QueryClientProvider client={queryClient}>
      <ClientProvider value={client}>
        <MainToolbar onPreview={onPreview} />
      </ClientProvider>
    </QueryClientProvider>
  )

  const previewButton = output.getByLabelText("review changes")
  await userEvent.click(previewButton)

  expect(onPreview).toHaveBeenCalled()
})

test("preview mode shows back and save buttons", async () => {
  const client = new Client(new ApiClient(), store)
  client.configClient.store
    .getState()
    .setDraft(buildSection({ key: "mock", dirty: true, schema: { name: "Mock Section", key: "mock" } }))

  const onClose = vitest.fn()

  const output = render(
    <QueryClientProvider client={queryClient}>
      <ClientProvider value={client}>
        <MainToolbar previewingChanges onClosePreview={onClose} />
      </ClientProvider>
    </QueryClientProvider>
  )

  const backButton = output.getByLabelText("back to editor")
  const reloadButton = output.getByLabelText("validate and save changes to server")

  expect(backButton).not.toBeNull()
  expect(reloadButton).not.toBeNull()

  await userEvent.click(backButton)

  expect(onClose).toHaveBeenCalled()
})

test.skip("status updates from store", async () => {
  const client = new Client(new ApiClient(), store)

  const output = render(
    <QueryClientProvider client={queryClient}>
      <ClientProvider value={client}>
        <MainToolbar />
      </ClientProvider>
    </QueryClientProvider>
  )

  const statusEl = output.container.querySelector<HTMLDivElement>("#launcher-status")
  if (!statusEl) throw new Error("status element not found")
  expect(statusEl.textContent?.includes(" active")).toBe(true)

  act(() => {
    client.configClient.store.getState().setServerStatus({ launcher: "inactive" })
  })
  expect(statusEl.textContent?.includes(" inactive")).toBe(true)

  act(() => {
    client.configClient.store.getState().setServerStatus({ launcher: "error" })
  })
  expect(statusEl.textContent?.includes(" error")).toBe(true)
})
