import { useEffect, useMemo, type JSX, type PropsWithChildren } from "react"
import { AWS } from "./aws"
import { CredentialsContext, type Credentials } from "./credentials_context"
import { Databricks } from "./databricks"
import { Snowflake } from "./snowflake"
import { useApiClient } from "@/lib/api/api_client"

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

  return <CredentialsContext.Provider value={credentials}>{children}</CredentialsContext.Provider>
}
