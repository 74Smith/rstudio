import { render, renderHook, type RenderHookOptions, type RenderOptions } from "@testing-library/react"
import { type ReactElement } from "react"
import { TestWrapper } from "./test_wrapper"

const customRender = (ui: ReactElement, options?: Omit<RenderOptions, "wrapper">) =>
  render(ui, { wrapper: TestWrapper, ...options })

export function customRenderHook<T>(render: () => T, options?: Omit<RenderHookOptions<T>, "wrapper">) {
  return renderHook(render, { wrapper: TestWrapper, ...options })
}

export * from "@testing-library/react"
export { customRender as render, customRenderHook as renderHook }
