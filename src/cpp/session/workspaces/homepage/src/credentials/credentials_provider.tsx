import { useMemo, type JSX, type PropsWithChildren } from "react"
import { AWS } from "./aws"
import { CredentialsContext, type Credentials } from "./credentials_context"
import { Databricks } from "./databricks"
import { Snowflake } from "./snowflake"
import { CustomOAuth } from "./custom_oauth"
import { useApiClient } from "@/lib/api/api_client"
import { useAwsRoles, useOAuthProviders, useSnowflakeRoles } from "@/lib/api/queries"

export const CredentialsProvider = ({ value, children }: PropsWithChildren<{ value?: Credentials }>): JSX.Element => {
  const apiClient = useApiClient()

  const { data: oAuthIntegrations } = useOAuthProviders()
  const { data: snowflakeRoles } = useSnowflakeRoles()
  const { data: awsRoles } = useAwsRoles()

  const credentials = useMemo(() => {
    const creds = {
      aws: new AWS(awsRoles ?? []),
      databricks: new Databricks(apiClient, oAuthIntegrations?.get("databricks")),
      snowflake: new Snowflake(apiClient, new Map(), oAuthIntegrations?.get("snowflake"), snowflakeRoles),
      customOAuth: new CustomOAuth(apiClient, oAuthIntegrations?.get("custom")),
      ...value
    }

    for (const key in creds) {
      creds[key as keyof typeof credentials].init()
    }

    return creds
  }, [apiClient, value, oAuthIntegrations, snowflakeRoles, awsRoles])

  return <CredentialsContext.Provider value={credentials}>{children}</CredentialsContext.Provider>
}
