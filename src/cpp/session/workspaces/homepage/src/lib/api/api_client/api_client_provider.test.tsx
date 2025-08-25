import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { render } from "@testing-library/react"
import { http, HttpResponse } from "msw"
import { describe, expect, test } from "vitest"
import { useModel } from "../queries"
import { ApiClient } from "../api_client"
import { ApiClientProvider } from "./api_client_provider"
import { server } from "@/test/server"
import { MOCK_MODEL } from "@/test/handlers"

describe("ApiClientProvider", async () => {
  test("smoke test", () => {
    const Wrapper = ({ children }: { children: React.ReactNode }) => {
      const queryClient = new QueryClient()
      return (
        <QueryClientProvider client={queryClient}>
          <ApiClientProvider value={new ApiClient()}>{children}</ApiClientProvider>
        </QueryClientProvider>
      )
    }
    const Comp = () => {
      const { data } = useModel()
      return <div>Hello, world! {JSON.stringify(data)}</div>
    }

    server.use(
      http.get("/api/model", () => {
        return HttpResponse.json(MOCK_MODEL, { status: 200 })
      })
    )

    const { getByText } = render(<Comp />, { wrapper: Wrapper })
    expect(getByText("Hello, world!")).toBeDefined()
  })

  test.todo("redirects to sign in page when unauthorized")
})
