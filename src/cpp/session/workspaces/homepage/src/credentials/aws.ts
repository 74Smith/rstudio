import type { AwsRolesResult } from "@/lib/api/types"
import { Credential } from "./credential"
import type { ApiClient } from "@/lib/api/api_client"

const DEFAULT_AWS_ROLE = "default-aws-role"

export interface AWSEvents {
  error: (error: string) => void
}

export class AWS extends Credential<string> {
  apiClient: ApiClient

  constructor(apiClient: ApiClient) {
    super(DEFAULT_AWS_ROLE)
    this.apiClient = apiClient
    this.providerName = "AWS"
  }

  getCredentialName(role?: string) {
    const [, foundRole] = this.getCredential(role)
    const truncated = foundRole?.split("/").at(1)
    return truncated ?? foundRole ?? "AWS"
  }

  /**
   * Populates available AWS roles.
   */
  public async fetchCredentials() {
    let result: AwsRolesResult
    try {
      // TODO: zod here
      result = await this.apiClient.getAwsRoles()
    } catch (_err) {
      throw Error("There was an error parsing the response from the server")
    }

    if (result.error?.error) {
      if (result.error.error.code == 21) {
        // not allowed by license. Return empty array
        return []
      }

      throw Error(`Could not fetch AWS roles: ${result.error.message}`)
    }

    if (!result.result) {
      // No AWS roles available.
      return []
    }

    const roles: string[] = result.role_arns ?? []
    roles.sort((a: string, b: string) => a.localeCompare(b))
    return roles
  }
}

export const TEST_ROLE_ARNS = (): string[] => [
  "arn:aws:iam::123456789012:role/dev",
  "arn:aws:iam::123456789012:role/datascience",
  "arn:aws:iam::123456789012:role/admin",
  "arn:aws:iam::109876543210:role/manager",
  "arn:aws:iam::109876543210:role/supervisor"
]
