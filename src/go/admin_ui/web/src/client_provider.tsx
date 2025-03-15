import { ApiClient } from "@/lib/api"
import { Client } from "@/lib/client"
import { store } from "@/lib/store"
import { JSX, PropsWithChildren, createContext, useContext } from "react"

declare global {
  interface Window {
    client: Client
  }
}

const apiClient = new ApiClient()
const client = new Client(apiClient, store)
if (import.meta.env.DEV) {
  window.client = client
}

export const ClientContext = createContext(client)

export const ClientProvider = ({ value, children }: PropsWithChildren<{ value?: Client }>): JSX.Element => {
  return <ClientContext.Provider value={value ?? client}>{children}</ClientContext.Provider>
}

export function useClient() {
  return useContext(ClientContext)
}
