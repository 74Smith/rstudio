import { type JSX, type PropsWithChildren } from "react"
import { ApiClientContext } from "./api_client_context"
import { ApiClient } from "@/lib/api"

export const ApiClientProvider = ({ value, children }: PropsWithChildren<{ value: ApiClient }>): JSX.Element => {
  return <ApiClientContext.Provider value={value}>{children}</ApiClientContext.Provider>
}
