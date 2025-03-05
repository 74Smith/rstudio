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

export const ClientProvider = (props: PropsWithChildren): JSX.Element => {
  return <ClientContext.Provider value={client}>{props.children}</ClientContext.Provider>
}

export function useClient() {
  return useContext(ClientContext)
}
