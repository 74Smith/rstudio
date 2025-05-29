import { SettingsHeader } from "@/components/settings/settings_header"
import { AwsControl } from "@/credentials/aws_control"
import { CredentialsContext } from "@/credentials/credentials_provider"
import { DatabricksControl } from "@/credentials/databricks_control"
import { SnowflakeControl } from "@/credentials/snowflake_control"
import { useContext } from "react"

export function CredentialsPage() {
  const { aws, databricks, snowflake } = useContext(CredentialsContext)

  return (
    <div>
      <SettingsHeader>Managed Credentials</SettingsHeader>
      <div className="flex flex-col gap-4">
        <AwsControl aws={aws} />
        <DatabricksControl databricks={databricks} />
        <SnowflakeControl snowflake={snowflake} />
      </div>
    </div>
  )
}
