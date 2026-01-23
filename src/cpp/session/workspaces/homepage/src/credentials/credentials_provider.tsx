import { useEffect, useMemo, type JSX, type PropsWithChildren } from "react"
import { AWS } from "./aws"
import { CredentialsContext, type Credentials } from "./credentials_context"
import { Databricks } from "./databricks"
import { Snowflake } from "./snowflake"
import { CustomOAuth } from "./custom_oauth"
import { useApiClient } from "@/lib/api/api_client"
import { useOAuthProviders } from "@/lib/api/queries"

export const CredentialsProvider = ({ value, children }: PropsWithChildren<{ value?: Credentials }>): JSX.Element => {
  const apiClient = useApiClient()

  const { data: oAuthIntegrations } = useOAuthProviders()

  const credentials = useMemo(() => {
    const creds = {
      aws: new AWS(apiClient),
      databricks: new Databricks(apiClient, oAuthIntegrations?.get("databricks")),
      snowflake: new Snowflake(apiClient, new Map(), oAuthIntegrations?.get("snowflake")),
      customOAuth: new CustomOAuth(apiClient, oAuthIntegrations?.get("custom")),
      ...value
    }
    return creds
  }, [apiClient, value, oAuthIntegrations])

  useEffect(() => {
    credentials.aws.init()
    credentials.databricks.init()
    credentials.snowflake.init()
    credentials.customOAuth.init()
  }, [credentials])

  return <CredentialsContext.Provider value={credentials}>{children}</CredentialsContext.Provider>
}
