import { ISnowflakeAccountsResult, ISnowflakeRolesResult, ISnowflakeRefreshRolesResult } from 'client/Interface';
import { WorkbenchOAuthClient } from '../client/WorkbenchOAuthClient';
import { Credential } from './Credential';
import { OAuthClient, SnowflakeRole, SnowflakeAccount, SnowflakeAccountOptions } from '../launcher/LauncherModel';
import { handle401 } from '../client/Navigation';

const DEFAULT_SNOWFLAKE_ROLE = 'default-snowflake-role';

/**
 * Valid unquoted identifiers must
 * - Start with a letter (A-Z, a-z) or an underscore ("_").
 * - Contain only letters, underscores, decimal digits (0-9), and dollar signs ("$").
 *
 * See https://docs.snowflake.com/en/sql-reference/identifiers-syntax
 */
const IDENTIFIER_REGEX = /^[a-zA-Z_][a-zA-Z0-9_$]*$/;

const isValidIdentifier = (identifier: string): boolean => {
  return identifier === '' || IDENTIFIER_REGEX.test(identifier);
};

const isQuotedIdentifier = (identifier: string): boolean => {
  return identifier.startsWith('"') && identifier.endsWith('"');
};

export const toValidIdentifier = (identifier: string): string => {
  if (isQuotedIdentifier(identifier)) {
    return identifier;
  } else if (identifier !== '' && !IDENTIFIER_REGEX.test(identifier)) {
    return `"${identifier}"`;
  };

  return identifier;
};

interface DefaultCredential {
  defaultAccountId: string;
  defaultRole: string;
}

export class Snowflake extends Credential<SnowflakeRole> {
  accounts: Map<string, SnowflakeAccount>;
  refreshAllowed = false;
  constructor(
    accounts = new Map<string, SnowflakeAccount>()
  ) { 
    super(DEFAULT_SNOWFLAKE_ROLE, 'uid'); 
    this.accounts = accounts;
    this.providerName = 'Snowflake';
  }
  private idIdx = 0;

  getDefaultCredential(): string | undefined {
    const defaultCred = localStorage.getItem(this.storageKey);
    if (!defaultCred) {
      return this.credentials.at(0)?.uid;
    }
    const { defaultAccountId, defaultRole } = JSON.parse(defaultCred) as DefaultCredential;
    return this.getSnowflakeCredUid(defaultAccountId, defaultRole);
  }

  setDefaultCredential(credential?: string) {
    super.setDefaultCredential(credential);
    try  {
      const { defaultAccountId, defaultRole } = JSON.parse(credential || '{}') as DefaultCredential;
      this.defaultCredential = this.getSnowflakeCredUid(defaultAccountId, defaultRole);
    } catch (err) {
      // do nothing
    }
  }

  getCredentialName(uid?: string) {
    const [ , role ] = this.getCredential(uid);

    const accountName = role?.account_display_name || role?.account_id;
    if (accountName && role.name) { return `${accountName}:${role.name}`; }

    return role?.account_display_name || role?.account_id || 'Snowflake';
  }

  /**
   * Prepares the scope parameter for a given role name for use in the OAuth
   * flow.
   *
   * Snowflake roles that are wrapped in quotes may contain characters that must
   * be URL encoded. In this case, the role name must be URL encoded and the
   * scope parameter must be formatted as session:role-encoded:urlEncodedRoleName.
   * 
   * See https://docs.snowflake.com/en/user-guide/oauth-custom#scope
   *
   * @param roleName - The name of the role to prepare the scope parameter for.
   * @returns A string representing the scope for the role, either encoded or not.
   */
  prepareScopeParam(roleName: string) {
    if (isValidIdentifier(roleName)) {
      return `session:role:${roleName}`;
    } else {
      if (isQuotedIdentifier(roleName)) {
        roleName = roleName.slice(1, -1);
      }
      return `session:role-encoded:${encodeURIComponent(roleName)}`;
    }
  }

  /**
   * Extracts the role name from a given session role scope string.
   * 
   * Snowflake allows role identifiers to contain spaces and special characters
   * if wrapped in double-quotes. When extracting the role name from the scope,
   * we check if it contains spaces or special characters, and wrap it in
   * double quotes so that it will match the role identifier.
   * 
   * @param scope - The scope string from which to extract the role name.
   * @returns The extracted role name, wrapped in double quotes if it contains
   * spaces or special characters.
   */
  extractRoleFromScope(scope: string) {
    // If "session:role:" is found in the returned scope, we can assume that
    // the role name is the next part of the scope
    let roleName = '';
    if (scope.indexOf('session:role:') !== -1) {
      roleName = toValidIdentifier(scope.slice(scope.indexOf('session:role:') + 'session:role:'.length));
    }

    return roleName;
  }

  /**
   * Populates available Snowflake roles.
   */
  public async fetchCredentials() {
    if (!this.csrfToken || this.csrfToken === '') {
      return [];
    }

    // Query the Workbench server for available Snowflake accounts.
    const accountsResponse = await fetch(`${this.urlPrefix}snowflake_accounts`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        'X-RS-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'snowflake_accounts'
      })
    });

    handle401(accountsResponse);

    if (accountsResponse.status !== 200) {
      throw Error(`Could not fetch Snowflake accounts. Request failed with status ${accountsResponse.statusText}`);
    }

    let accountsResult: ISnowflakeAccountsResult;
    try {
      accountsResult = await accountsResponse.json();
    } catch (err) {
      throw Error('There was an error parsing the response from the server');
    }

    if (accountsResult.error) {
      throw Error(`Could not fetch Snowflake accounts: ${accountsResult.error?.message}`);
    }
    if (!accountsResult.result || !accountsResult.accounts) {
      // No Snowflake accounts configured.
      return [];
    }

    for (const entry of accountsResult.accounts) {
      this.accounts.set(entry.account_id, entry);
    }

    // Query the Workbench server for available Snowflake roles.
    const response = await fetch(`${this.urlPrefix}snowflake_roles`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        'X-RS-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'snowflake_roles'
      })
    });

    handle401(response);

    let rolesResult: ISnowflakeRolesResult;
    try {
      rolesResult = await response.json();
    } catch (err) {
      throw Error('There was an error parsing the response from the server');
    }

    if (rolesResult.error) {
      throw Error(`Could not fetch Snowflake roles: ${rolesResult.error?.message}`);
    }

    if (!rolesResult.result || !rolesResult.roles) {
      // No Snowflake accounts configured.
      return [];
    }

    this.refreshAllowed = rolesResult.refresh_allowed || false;

    const roles: SnowflakeRole[] = [];
    for (const entry of rolesResult.roles) {
      const roleAccount = this.accounts.get(entry.account_id);
      const role: SnowflakeRole = { ...entry, account_display_name: roleAccount?.display_name, uid: this.newUid(), oauth_client: null, registered: true };
      roles.push(role);
    }
    // iterate through accounts and add a default role for each
    for (const account of this.accounts.values()) {
      const defaultRole: SnowflakeRole = {
        account_id: account.account_id,
        account_display_name: account.display_name,
        name: '',
        authenticated: false,
        oauth_client: null,
        uid: this.newUid(),
        registered: false
      };
      roles.push(defaultRole);
    }
    return roles;
  }

  pendingAddRoles = new Set<string>();

  public async addRole(accountId: string, roleName: string) {
    if (!this.csrfToken || this.csrfToken === '') {
      return;
    }

    // a user could potentially try to add a role that they already have
    const existingUid = this.getSnowflakeCredUid(accountId, roleName);
    if (typeof existingUid === 'string') { return; }

    let uid = '';

    try {
      const roleAccount = this.accounts.get(accountId);
      if (!roleAccount) {
        throw Error('Could not find Snowflake account');
      }

      uid = this.newUid();

      this.credentials = [ ...this.credentials, {
        account_id: accountId,
        name: roleName,
        account_display_name: roleAccount.display_name,
        authenticated: false,
        oauth_client: null,
        uid,
        registered: false
      } ];

      this.pendingAddRoles.add(uid);
      this.setUseCredential(false);
      this.fire('credentials', this.credentials);
      
      // attempt to sign in to the new role
      await this.signIn(uid);

      const newRole = this.credentials.find(role => role.uid === uid);
      this.clearPendingAddRole(uid);

      if (!newRole) {
        throw Error('Could not sign in to Snowflake role');
      }

      if (!newRole.name) {
        throw Error('Could not resolve Snowflake role name');
      }

      if (!newRole.registered) {
        throw Error('Could not register new Snowflake role');
      }

      // promote temporary role to permanent role
      newRole.uid = this.newUid();
      this.credentials = [ ...this.credentials, newRole ];
      this.fire('add-credential', newRole);
      this.fire('credentials', this.credentials);
    } catch (err) {
      this.clearPendingAddRole(uid);
      this.fire('credentials', this.credentials);
      this.fire('error', (err as Error).message);
    }
  }

  clearPendingAddRole(uid?: string) {
    if (!uid) { return; }
    // only remove from credentials list if 
    // pendingAddRoles has the target uid
    if (this.pendingAddRoles.delete(uid)) {
      const [ index ] = this.getCredential(uid);
      if (index !== -1) {
        this.credentials.splice(index, 1);
        this.credentials = [ ...this.credentials ];
      }
    }
  }

  getSnowflakeCredUid(accountId?: string, roleName?: string) {
    if (!this.credentials || this.credentials.length === 0) { return; }
    if (!accountId) { return; }
    const role = this.credentials.find(r => r.account_id === accountId && r.name === roleName);
    return role?.uid;
  }

  async signIn(targetUid: string) {
    if (!this.csrfToken) { return; }

    let [ roleIndex, role ] = this.getCredential(targetUid);
    if (!role) { return; }
    if (!this.canAuthenticate(role.uid)) { return; }

    // The legacy homepage has been moved to the /n/ prefix, but we also support /s/ just in case.
    const split = window.location.href.includes('/n/') ? '/n/' : '/s/';
    const serverUrl = window.location.href.split(split)[0];

    const scopes = [ 'refresh_token' ];
    if (role.name !== '') {
      scopes.push(this.prepareScopeParam(role.name));
    }
    const account = this.accounts.get(role.account_id);
    if (!account) { return; }
    role.oauth_client = new WorkbenchOAuthClient(
      account.client_id,
      account.auth_url,
      account.issuer,
      scopes,
      serverUrl,
      this.csrfToken);

    let scope: string | undefined;
    try {
      scope = await super.signIn(targetUid);
    } catch (err) {
      this.fire('error', (err as Error).message, targetUid);
      return;
    }
    if (typeof scope === 'undefined') { return; }

    const roleName = this.extractRoleFromScope(scope);

    // If we signed in to the default role, we either want to select the resolved role
    // or add the new role to the list of credentials.
    if (role.name === '') {
      const defaultRole = this.credentials[roleIndex];
      const existingRole = this.credentials.find(
        (r, idx) => r.account_id === role?.account_id && r.name === roleName && idx !== roleIndex);
      if (existingRole) {
        // We already have a credential for this role, so we can just select it.
        this.setActiveCredential(existingRole.uid);
        targetUid = existingRole.uid;
      } else {
        // We need to add this role to the list of credentials.
        const newRoleUid = this.newUid();
        this.credentials = [ ...this.credentials, {
          ...defaultRole,
          name: roleName,
          uid: newRoleUid,
          registered: false
        } ];
        this.setActiveCredential(newRoleUid);
        targetUid = newRoleUid;
      }
    }
    
    // Get the updated role after signing in
    [ roleIndex, role ] = this.getCredential(targetUid);
    if (!role) { return; }

    if (!role.registered) {
      try {
        await this.registerRole(this.credentials[roleIndex]);
        this.credentials[roleIndex].registered = true;
      } catch (err) {
        this.fire('error', (err as Error).message, targetUid);
      }
    }

    // Now that we have a credential, attempt to refresh the roles
    // if it errors, we will still have the new role
    await this.refreshRoles();
    
    this.fire('credentials', this.credentials);
    return scope;
  }

  async cancelSignIn(targetUid?: string) {
    try {
      await super.cancelSignIn(targetUid);
    } finally {
      this.clearPendingAddRole(targetUid);
      this.fire('credentials', this.credentials);
    }
  }

  async signOut(targetUid?: string, client?: OAuthClient) {
    if (!this.csrfToken || !targetUid) { return; }

    const [ , role ] = this.getCredential(targetUid);
    if (!role) { return; }

    // Create a partial OAuth client to allow clearing the tokens (which only
    // requires the issuer).
    if (!client) {
      const account = this.accounts.get(role.account_id);
      if (!account) { return; }

      // The legacy homepage has been moved to the /n/ prefix, but we also support /s/ just in case.
      const split = window.location.href.includes('/n/') ? '/n/' : '/s/';
      const serverUrl = window.location.href.split(split)[0];

      client = new WorkbenchOAuthClient(
        '', '', account.issuer, [], serverUrl, this.csrfToken);
    }

    try {
      await client.clearTokens();
      this.fire('signed-out', role);
    } catch (err) {
      this.fire('error', (err as Error).message, targetUid);
    }

    // Mark all of the roles that use this account as unauthenticated now.
    this.credentials = this.credentials.map(r => {
      if (r.account_id == role.account_id) {
        r.authenticated = false;
      }
      return r;
    });
    this.fire('credentials', this.credentials);
  }

  async refreshRoles() {
    if (!this.csrfToken || this.csrfToken === '') {
      return;
    }

    if(!this.refreshAllowed) { return; }

    // Query Worbench to refresh the Snowflake roles
    const response = await fetch(`${this.urlPrefix}refresh_snowflake_roles`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        'X-RS-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'refresh_snowflake_roles'
      })
    });

    handle401(response);

    let rolesResult: ISnowflakeRefreshRolesResult;
    try {
      rolesResult = await response.json();
    } catch (err) {
      this.fire('error', 'Could not refresh Snowflake roles: error parsing refresh roles response');
      return;
    }

    if (rolesResult.error) {
      this.fire('error', `Could not refresh Snowflake roles: ${rolesResult.error?.message}`);
      return;
    }

    if (!rolesResult.result || !rolesResult.roles) {
      return;
    }

    // Create refreshed roles
    const refreshedRoles: SnowflakeRole[] = [];
    for (const entry of rolesResult.roles) {
      const roleAccount = this.accounts.get(entry.account_id);
      const role: SnowflakeRole = {
        ...entry,
        account_display_name: roleAccount?.display_name,
        uid: this.getSnowflakeCredUid(roleAccount?.account_id, entry.name) || this.newUid(),
        oauth_client: null,
        registered: true
      };
      refreshedRoles.push(role);
    }

    // Iterate through accounts and re-add a default role for each
    for (const account of this.accounts.values()) {
      const defaultRole: SnowflakeRole = {
        account_id: account.account_id,
        account_display_name: account.display_name,
        name: '',
        authenticated: false,
        oauth_client: null,
        uid: this.getSnowflakeCredUid(account.account_id, '') || this.newUid(),
        registered: false
      };
      refreshedRoles.push(defaultRole);
    }

    // Update the credentials with the refreshed roles
    this.credentials = refreshedRoles;
    this.fire('credentials', this.credentials);
  }

  newUid() {
    return `snowflake-role-${this.idIdx++}`;
  }

  async registerRole(role: SnowflakeRole) {
    if (!this.csrfToken || this.csrfToken === '') {
      return;
    }
    // add the role to the server
    const response = await fetch(`${this.urlPrefix}api/add_app_role`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        'X-RS-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'add_app_role',
        params: [
          {
            app_name: 'snowflake',
            instance_id: role.account_id,
            role_name: role.name
          }
        ]
      })
    });

    handle401(response);

    if (response.status !== 200) {
      throw Error(`Could not add Snowflake role. Request failed with status ${response.statusText}`);
    }

    let result;
    try {      
      result = await response.json();
    } catch (err) {
      throw Error('There was an error parsing the response from the server');
    }

    if (result.error) {
      throw Error(`Could not add Snowflake role: ${result.error?.message}`);
    }
  }

  getAccountOptions(roles = this.credentials) {
    return getAccountOptions(roles);
  }
}

export function getAccountOptions(roles: SnowflakeRole[]) {
  const accounts: SnowflakeAccountOptions[] = [];
  for (const role of roles) {
    const account = accounts.find(account => account.id === role.account_id);
    if (!account) {
      accounts.push({ id: role.account_id, display_name: role.account_display_name, roles: [ role ] });
    } else {
      account.roles.push(role);
    }
  }
  // sort by account name
  accounts.sort((a, b) => a.id.localeCompare(b.id));
  // sort by role name
  for (const account of accounts) {
    account.roles.sort((a, b) => a.name.localeCompare(b.name));
  }
  return accounts;
}

export const testAccounts = (): SnowflakeAccount[] => ([
  {
    'account_id': 'posit-software-pbc-dev',
    'client_id': 'NKMV',
    'issuer': 'https://posit-software-pbc-dev.snowflakecomputing.com/oauth',
    'auth_url': 'https://posit-software-pbc-dev.snowflakecomputing.com/oauth/authorize',
    'display_name': 'POSIT_SOFTWARE_PBC_DEV'
  },
  {
    'account_id': 'posit-software-pbc',
    'client_id': '3bot',
    'issuer': 'https://posit-software-pbc.snowflakecomputing.com/oauth',
    'auth_url': 'https://posit-software-pbc.snowflakecomputing.com/oauth/authorize',
    'display_name': 'POSIT_SOFTWARE_PBC'
  }
]);

export const testAccountsMap = () => new Map(testAccounts().map(account => [ account.account_id, account ]));

export const testRoles = (): SnowflakeRole[] => ([ 
  {
    account_id: 'posit-software-pbc-dev',
    name: '',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-0',
    registered: false
  },
  {
    account_id: 'posit-software-pbc-dev',
    name: 'DEVELOPER',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-1',
    registered: false
  },
  {
    account_id: 'posit-software-pbc-dev',
    name: '"APP GROUP - SNOWFLAKE-DEV - DEVELOPER"',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-2',
    registered: false
  },
  {
    account_id: 'posit-software-pbc',
    name: '',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-3',
    registered: false
  },
  {
    account_id: 'posit-software-pbc',
    name: 'DEVELOPER',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-4',
    registered: false
  }
]);

