import { beforeEach, expect, test, vitest } from "vitest"
import { MainToolbar } from "./main_toolbar.tsx"
import { act, render } from "@testing-library/react"
import { Client } from "@/lib/client"
import { store } from "@/lib/store"
import { ClientProvider } from "@/client_provider"
import { ApiClient } from "@/lib/api"
import userEvent from "@testing-library/user-event"
import { buildSection } from "@/lib/utils"

beforeEach(() => {
  store.getState().reset()
})

test("buttons disabled when no changes", () => {
  const client = new Client(new ApiClient(), store)

  const output = render(
    <ClientProvider value={client}>
      <MainToolbar />
    </ClientProvider>
  )

  const previewButton = output.getByLabelText("preview changes")

  expect(previewButton.getAttribute("disabled")).not.toBeNull()
})

test("buttons enabled when there are changes", () => {
  const client = new Client(new ApiClient(), store)
  client.configClient.store
    .getState()
    .setDraft(buildSection({ key: "mock", value: [], dirty: true, schema: { name: "Mock Section", key: "mock" } }))

  const output = render(
    <ClientProvider value={client}>
      <MainToolbar />
    </ClientProvider>
  )

  const previewButton = output.getByLabelText("preview changes")

  expect(previewButton.getAttribute("disabled")).toBeNull()
})

test("preview button toggles preview mode", async () => {
  const client = new Client(new ApiClient(), store)
  client.configClient.store
    .getState()
    .setDraft(buildSection({ key: "mock", value: [], dirty: true, schema: { name: "Mock Section", key: "mock" } }))

  const onPreview = vitest.fn()

  const output = render(
    <ClientProvider value={client}>
      <MainToolbar onPreview={onPreview} />
    </ClientProvider>
  )

  const previewButton = output.getByLabelText("preview changes")
  await userEvent.click(previewButton)

  expect(onPreview).toHaveBeenCalled()
})

test("preview mode shows back and reload buttons", async () => {
  const client = new Client(new ApiClient(), store)
  client.configClient.store
    .getState()
    .setDraft(buildSection({ key: "mock", value: [], dirty: true, schema: { name: "Mock Section", key: "mock" } }))

  const onClose = vitest.fn()

  const output = render(
    <ClientProvider value={client}>
      <MainToolbar previewingChanges onClosePreview={onClose} />
    </ClientProvider>
  )

  const backButton = output.getByLabelText("back to editor")
  const reloadButton = output.getByLabelText("reload server")

  expect(backButton).not.toBeNull()
  expect(reloadButton).not.toBeNull()

  await userEvent.click(backButton)

  expect(onClose).toHaveBeenCalled()
})

test("status updates from store", async () => {
  const client = new Client(new ApiClient(), store)

  const output = render(
    <ClientProvider value={client}>
      <MainToolbar />
    </ClientProvider>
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
