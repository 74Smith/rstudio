import { Credential } from "./credential"
import { WorkbenchOAuthClient } from "@/lib/api/workbench_oauth_client"
import type { ApiClient } from "@/lib/api/api_client"
import { env } from "@/env"
import type { ZodCustomOAuthIntegration, ZodOAuthIntegration, ZodOAuthProvider } from "@/lib/api/schemas"
import type { OAuthClient } from "@/lib/api/launcher_types"

const STORAGE_KEY = "custom-oauth-provider"

export type CustomOAuthIntegration = ZodCustomOAuthIntegration & {
  oauth_client: null | OAuthClient
}

export class CustomOAuth extends Credential<CustomOAuthIntegration> {
  apiClient: ApiClient

  existingCredentials: ZodCustomOAuthIntegration[] = []

  constructor(apiClient: ApiClient, existingProvider?: ZodOAuthProvider) {
    super(STORAGE_KEY, "client_id")
    this.apiClient = apiClient
    this.providerName = "Custom OAuth"

    if (existingProvider) {
      if (existingProvider.error) {
        this.apiError = existingProvider.error
      }
      this.existingCredentials = existingProvider.integrations.filter(
        (int: ZodOAuthIntegration): int is ZodCustomOAuthIntegration => {
          return int.type === "custom"
        }
      )
    }
  }

  getCredentialName(instanceUrl?: string) {
    const [, instance] = this.getCredential(instanceUrl)
    return instance?.display_name ?? instance?.name ?? instance?.client_id ?? "Custom Integration"
  }

  async fetchCredentials() {
    const result = this.existingCredentials

    const serverUrl = new URL(env.PUBLIC_SERVER_API_PATH_PREFIX, window.location.href).toString()
    const instances: CustomOAuthIntegration[] = []
    for (const entry of result) {
      const instance: CustomOAuthIntegration = { ...entry, oauth_client: null }
      instance.oauth_client = new WorkbenchOAuthClient(
        entry.client_id,
        entry.auth_url,
        entry.auth_url + "/oidc",
        entry.scopes,
        serverUrl,
        this.apiClient.csrfToken
      )
      instances.push(instance)
    }

    return instances
  }
}
