import { beforeEach, expect, test } from "vitest"
import { MainToolbar } from "./main_toolbar.tsx"
import { act, render } from "@testing-library/react"
import { Client } from "@/lib/client.ts"
import { store } from "@/lib/store.ts"
import { ClientProvider } from "@/client_provider.tsx"
import { ApiClient } from "@/lib/api.ts"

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
  const reloadButton = output.getByLabelText("reload server")

  expect(previewButton.getAttribute("disabled")).not.toBeNull()
  expect(reloadButton.getAttribute("disabled")).not.toBeNull()
})

test("buttons enabled when there are changes", () => {
  const client = new Client(new ApiClient(), store)
  client.configClient.store.getState().setDirty(["test"], true)

  const output = render(
    <ClientProvider value={client}>
      <MainToolbar />
    </ClientProvider>
  )

  const previewButton = output.getByLabelText("preview changes")
  const reloadButton = output.getByLabelText("reload server")

  expect(previewButton.getAttribute("disabled")).toBeNull()
  expect(reloadButton.getAttribute("disabled")).toBeNull()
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
