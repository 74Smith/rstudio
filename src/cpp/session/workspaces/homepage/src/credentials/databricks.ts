import type { DatabricksInstancesResult } from "@/lib/api/types"
import { WorkbenchOAuthClient } from "@/lib/api/workbench_oauth_client"
import { Credential } from "./credential"
import type { DatabricksInstance } from "@/lib/api/launcher_types"
import type { ApiClient } from "@/lib/api/api_client"

const DEFAULT_DATABRICKS_INSTANCE = "default-databricks-instance"

export class Databricks extends Credential<DatabricksInstance> {
  apiClient: ApiClient

  constructor(apiClient: ApiClient) {
    super(DEFAULT_DATABRICKS_INSTANCE, "url")
    this.apiClient = apiClient
    this.providerName = "Databricks"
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

    const serverUrl = window.location.href.split("/s/")[0]
    const instances: DatabricksInstance[] = []
    for (const entry of result.instances) {
      const instance: DatabricksInstance = { ...entry, oauth_client: null }
      instance.oauth_client = new WorkbenchOAuthClient(
        entry.client_id ?? "",
        entry.auth_url,
        entry.url + "/oidc",
        entry.scopes ?? ["all-apis", "offline_access"],
        serverUrl,
        this.apiClient.csrfToken
      )
      instances.push(instance)
    }

    return instances
  }
}

export const TEST_INSTANCES = (): DatabricksInstance[] => [
  {
    name: "main",
    url: "https://rstudio-partner-posit-default.cloud.databricks.com",
    authenticated: false,
    oauth_client: null
  },
  {
    name: "aws",
    display_name: "Example",
    url: "https://my-databricks-instance.com",
    authenticated: false,
    oauth_client: null
  }
]
