import { Credential } from "./credential"
import { WorkbenchOAuthClient } from "@/lib/api/workbench_oauth_client"
import type { ApiClient } from "@/lib/api/api_client"
import { env } from "@/env"
import type { ZodDatabricksIntegration, ZodOAuthIntegration, ZodOAuthProvider } from "@/lib/api/schemas"

const DEFAULT_DATABRICKS_INSTANCE = "default-databricks-instance"

type DatabricksIntegration = ZodDatabricksIntegration & { oauth_client: WorkbenchOAuthClient | null }

export class Databricks extends Credential<DatabricksIntegration> {
  apiClient: ApiClient

  existingCredentials: ZodDatabricksIntegration[] = []

  constructor(apiClient: ApiClient, existingProvider?: ZodOAuthProvider) {
    super(DEFAULT_DATABRICKS_INSTANCE, "url")
    this.apiClient = apiClient
    this.providerName = "Databricks"

    if (existingProvider) {
      if (existingProvider.error) {
        this.apiError = existingProvider.error
      }
      this.existingCredentials = existingProvider.integrations.filter(
        (int: ZodOAuthIntegration): int is ZodDatabricksIntegration => {
          return int.type === "databricks"
        }
      )
    }
  }

  getCredentialName(instanceUrl?: string) {
    const [, instance] = this.getCredential(instanceUrl)
    return instance?.display_name ?? instance?.name ?? instance?.url ?? "Databricks"
  }

  /**
   * Populates available Databricks instances.
   */
  async fetchCredentials() {
    // Query the Workbench server for available Databricks instances.
    /*
    let result: DatabricksInstancesResult

    try {
      result = await this.apiClient.getDatabricksInstances()
    } catch (_err) {
      throw Error("There was an error parsing the response from the server")
    }

    if (result.error) {
      throw Error(`Could not fetch Databricks instances: ${result.error.message}`)
    }

    if (!result.result || !result.instances) {
      // No Databricks instances configured.
      return []
    }
    */

    const result = this.existingCredentials

    const serverUrl = new URL(env.PUBLIC_SERVER_API_PATH_PREFIX, window.location.href).toString()
    const instances: DatabricksIntegration[] = []
    for (const entry of result) {
      const instance: DatabricksIntegration = { ...entry, oauth_client: null }
      instance.oauth_client = new WorkbenchOAuthClient(
        entry.client_id,
        entry.auth_url,
        entry.url + "/oidc",
        // azure has "special"™ Microsoft® scopes
        entry.scopes ?? ["all-apis", "offline_access"],
        serverUrl,
        this.apiClient.csrfToken
      )
      instances.push(instance)
    }

    return instances
  }
}
