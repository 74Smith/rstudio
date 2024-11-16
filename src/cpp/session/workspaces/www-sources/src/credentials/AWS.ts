import { handle401 } from '../client/Navigation';
import { IAwsRolesResult } from '../client/Interface';
import { Credential } from './Credential';

const DEFAULT_AWS_ROLE = 'default-aws-role';

export interface AWSEvents {
  'error': (error: string) => void
}

export class AWS extends Credential<string> {
  constructor() { 
    super(DEFAULT_AWS_ROLE);
    this.providerName = 'AWS'; 
  }

  getCredentialName(role?: string) {
    const [ , foundRole ] = this.getCredential(role);
    const truncated = foundRole?.split('/')?.at(1);
    return truncated || foundRole || 'AWS';
  }

  /**
   * Populates available AWS roles.
   */
  public async fetchCredentials() {
    const response = await fetch(`${this.urlPrefix}aws_roles`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        ...(this.csrfToken && { 'X-RS-CSRF-Token': this.csrfToken })
      },
      body: JSON.stringify({
        method: 'aws_roles'
      })
    });

    handle401(response);

    if (response.status !== 200) {
      throw Error(`Could not fetch AWS roles. Request failed with status ${response.statusText}`);
    }

    let result: IAwsRolesResult;
    try {
      result = await response.json();
    } catch (err) {
      throw Error('There was an error parsing the response from the server');
    }

    if (result.error?.error) {
      if (result.error.error.code == 21)
      {
        // not allowed by license. Return empty array
        return [];
      }
      
      throw Error(`Could not fetch AWS roles: ${result?.error.message}`);
    }

    if (!result.result) {
      // No AWS roles available.
      return [];
    }

    const roles: string[] = result.role_arns ?? [];
    roles.sort((a:string, b:string) => a.localeCompare(b));
    return roles;
  }
}
