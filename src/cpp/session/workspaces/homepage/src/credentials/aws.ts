import { Credential } from "./credential"

const DEFAULT_AWS_ROLE = "default-aws-role"

export interface AWSEvents {
  error: (error: string) => void
}

export class AWS extends Credential<string> {
  existingRoles: string[]

  constructor(existingRoles: string[]) {
    super(DEFAULT_AWS_ROLE)
    this.providerName = "AWS"
    this.existingRoles = existingRoles
  }

  getCredentialName(role?: string) {
    const [, foundRole] = this.getCredential(role)
    const truncated = foundRole?.split("/").at(1)
    return truncated ?? foundRole ?? "AWS"
  }

  public async fetchCredentials() {
    return this.existingRoles
  }
}
