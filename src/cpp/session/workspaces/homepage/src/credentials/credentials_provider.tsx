import { useEffect, useMemo, type JSX, type PropsWithChildren } from "react"
import { AWS } from "./aws"
import { CredentialsContext, type Credentials } from "./credentials_context"
import { Databricks } from "./databricks"
import { Snowflake } from "./snowflake"
import { CustomOAuth } from "./custom_oauth"
import { useApiClient } from "@/lib/api/api_client"
import { useOAuthIntegrations } from "@/lib/api/queries"

export const CredentialsProvider = ({ value, children }: PropsWithChildren<{ value?: Credentials }>): JSX.Element => {
  const apiClient = useApiClient()

  const { data: oAuthIntegrations } = useOAuthIntegrations()

  const credentials = useMemo(() => {
    const creds = {
      aws: new AWS(apiClient),
      databricks: new Databricks(apiClient, oAuthIntegrations),
      snowflake: new Snowflake(apiClient, new Map(), oAuthIntegrations),
      customOAuth: new CustomOAuth(apiClient, oAuthIntegrations),
      ...value
    }
    return creds
  }, [apiClient, value, oAuthIntegrations])

  useEffect(() => {
    for (const key in credentials) {
      credentials[key as keyof typeof credentials].init()
    }
  }, [credentials])

  return <CredentialsContext.Provider value={credentials}>{children}</CredentialsContext.Provider>
}
