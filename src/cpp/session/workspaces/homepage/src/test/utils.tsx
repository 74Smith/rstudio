import { ApiClientProvider } from "@/lib/api/api_client_provider"
import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { render, renderHook, type RenderHookOptions, type RenderOptions } from "@testing-library/react"
import React, { type ReactElement } from "react"

const AllTheProviders = ({ children }: { children: React.ReactNode }) => {
  const queryClient = new QueryClient({ defaultOptions: { queries: { retry: false } } })
  return (
    <QueryClientProvider client={queryClient}>
      <ApiClientProvider>{children}</ApiClientProvider>
    </QueryClientProvider>
  )
}

const customRender = (ui: ReactElement, options?: Omit<RenderOptions, "wrapper">) =>
  render(ui, { wrapper: AllTheProviders, ...options })

export function customRenderHook<T>(render: () => T, options?: Omit<RenderHookOptions<T>, "wrapper">) {
  return renderHook(render, { wrapper: AllTheProviders, ...options })
}

export * from "@testing-library/react"
export { customRender as render, customRenderHook as renderHook }
