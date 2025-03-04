import { Client } from "@/lib/client"
import { JSX, PropsWithChildren, createContext, useContext } from "react"
import { store } from "./lib/store"

declare global {
  interface Window {
    client: Client
  }
}

const client = new Client(store)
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
