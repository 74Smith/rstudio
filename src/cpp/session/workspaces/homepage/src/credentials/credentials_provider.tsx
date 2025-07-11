import { createContext, useContext, useEffect, useMemo, type JSX, type PropsWithChildren } from "react"
import { AWS } from "./aws"
import { Databricks } from "./databricks"
import { Snowflake } from "./snowflake"
import { ApiClient } from "@/lib/api/api_client"
import { useApiClient } from "@/lib/api/api_client_provider"

const apiClient = new ApiClient()

interface Credentials {
  aws: AWS
  databricks: Databricks
  snowflake: Snowflake
}

export const CredentialsContext = createContext<Credentials>({
  aws: new AWS(apiClient),
  databricks: new Databricks(apiClient),
  snowflake: new Snowflake(apiClient)
})

export const CredentialsProvider = ({ value, children }: PropsWithChildren<{ value?: Credentials }>): JSX.Element => {
  const apiClient = useApiClient()

  const credentials = useMemo(() => {
    const creds = {
      aws: new AWS(apiClient),
      databricks: new Databricks(apiClient),
      snowflake: new Snowflake(apiClient),
      ...value
    }
    return creds
  }, [apiClient, value])

  useEffect(() => {
    for (const key in credentials) {
      credentials[key as keyof typeof credentials].init()
    }
  }, [credentials])

  return <CredentialsContext.Provider value={value ?? credentials}>{children}</CredentialsContext.Provider>
}

export function useCredentials() {
  return useContext(CredentialsContext)
}
