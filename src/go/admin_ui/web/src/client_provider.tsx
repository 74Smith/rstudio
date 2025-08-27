import { Client } from "@/lib/client"
import { JSX, PropsWithChildren } from "react"
import { client, ClientContext } from "./client_context"

export const ClientProvider = ({ value, children }: PropsWithChildren<{ value?: Client }>): JSX.Element => {
  return <ClientContext.Provider value={value ?? client}>{children}</ClientContext.Provider>
}
