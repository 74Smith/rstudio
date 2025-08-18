import type { Meta, StoryObj } from "@storybook/react-vite"

import { delay, http, HttpResponse } from "msw"
import { useModel } from "./queries"

const Component = () => {
  const { data, status, error, isPending, isFetching, isLoading, refetch } = useModel()
  return (
    <div>
      <div onClick={() => refetch()} className="cursor-pointer">
        Refresh
      </div>
      <div>Status: {status}</div>
      <div>isLoading: {JSON.stringify(isLoading)}</div>
      <div>isFetching: {JSON.stringify(isFetching)}</div>
      <div>isPending: {JSON.stringify(isPending)}</div>
      <div>Data: {JSON.stringify(data)}</div>
      <div>Error: {JSON.stringify(error)}</div>
    </div>
  )
}

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Queries/Model",
  component: Component,
  parameters: {
    layout: "fullscreen"
  }
} satisfies Meta<typeof Component>

export default meta
type Story = StoryObj<typeof meta>

export const MockedSuccess: Story = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => {
          await delay(1_000)
          return HttpResponse.json({ username: "alice" })
        })
      ]
    }
  }
}

export const MockedError: Story = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => {
          await delay(1_000)
          return new HttpResponse(
            { foo: "Bar!" },
            {
              status: 400
            }
          )
        })
      ]
    }
  }
}

export const MockedLoading: Story = {
  parameters: {
    msw: {
      handlers: [
        http.get("/api/model", async () => {
          await delay("infinite")
        })
      ]
    }
  }
}
