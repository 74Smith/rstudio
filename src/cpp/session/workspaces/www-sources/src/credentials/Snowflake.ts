import { ISnowflakeAccountsResult } from 'client/Interface';
import { WorkbenchOAuthClient } from '../client/WorkbenchOAuthClient';
import { Credential } from './Credential';
import { SnowflakeAccount } from '../launcher/LauncherModel';

const DEFAULT_SNOWFLAKE_ACCOUNT = 'default-snowflake-account';

export interface SnowflakeEvents {
  'error': (error: string) => void
}

export class Snowflake extends Credential<SnowflakeAccount> {
  constructor() { super(DEFAULT_SNOWFLAKE_ACCOUNT, 'accountId'); }

  getCredentialName(accountId?: string) {
    const [ , account ] = this.getCredential(accountId);

    const accountName = account?.display_name || account?.accountId;
    if (accountName && account.role) { return `${accountName}:${account.role}`; }

    return account?.display_name || account?.accountId || 'Snowflake';
  }

  /**
   * Populates available Snowflake accounts.
   */
  public async fetchCredentials() {
    if (!this.csrfToken || this.csrfToken === '') {
      return [];
    }

    // Query the Workbench server for available Snowflake accounts.
    const response = await fetch(`${this.urlPrefix}snowflake_accounts`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        'X-RS-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'snowflake_accounts'
      })
    });

    if (response.status !== 200) {
      throw Error(`Could not fetch Snowflake accounts. Request failed with status ${response.statusText}`);
    }

    let result: ISnowflakeAccountsResult;
    try {
      result = await response.json();
    } catch (err) {
      throw Error('There was an error parsing the response from the server');
    }

    if (result.error) {
      throw Error(`Could not fetch Snowflake accounts: ${result.error?.message}`);
    }

    if (!result.result || !result.accounts) {
      // No Snowflake accounts configured.
      return [];
    }

    const serverUrl = window.location.href.split('/s/')[0];
    const accounts: SnowflakeAccount[] = [];
    for (const entry of result.accounts) {
      const account: SnowflakeAccount = { ...entry };
      if (!account.authenticated) {
        // Create an OAuth client for accounts that we aren't already signed in
        // to.
        account.oauth_client = new WorkbenchOAuthClient(
          entry.client_id,
          entry.auth_url,
          entry.issuer,
          [ 'refresh_token' ],
          serverUrl,
          this.csrfToken);
      }
      accounts.push(account);
    }
    return accounts;
  }

  async signIn(targetAccountId: string): Promise<string | undefined> {
    const accountIndex = this.credentials.findIndex(account => account.accountId === targetAccountId);
    if (accountIndex === -1) { return; }

    const scope = await super.signIn(targetAccountId);
    if (typeof scope === 'undefined') { return; }

    let role = '';
    for (const s of scope.split(' ')) {
      if (s.startsWith('session:role:')) {
        role = s.replace('session:role:', '');
        break;
      }
    }

    const account = this.credentials[accountIndex];
    this.credentials = this.credentials.with(accountIndex, { ...account, role });
    
    this.fire('credentials', this.credentials);
  }
}
