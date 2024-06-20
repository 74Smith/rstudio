import { SnowflakeAccount, SnowflakeRole } from '../launcher/LauncherModel';
import { Snowflake } from './Snowflake';

const testAccounts = (): SnowflakeAccount[] => ([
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

const testAccountsMap = () => new Map(testAccounts().map(account => [ account.account_id, account ]));

const testRoles = (): SnowflakeRole[] => ([ 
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
    account_id: 'posit-software-pbc',
    name: '',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-2',
    registered: false
  },
  {
    account_id: 'posit-software-pbc',
    name: 'DEVELOPER',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-3',
    registered: false
  }
]);

const localStore = (account?: string, role?: string) => window.localStorage.setItem(
  'default-snowflake-role',
  JSON.stringify({
    defaultAccountId: account ?? 'posit-software-pbc-dev',
    defaultRole: role ?? 'DEVELOPER'
  })
);

beforeEach(() => {
  window.localStorage.clear();
});

describe('Snowflake provider gets default credential', () => {
  test('no credentials loaded, no key in storage', () => {
    const provider = new Snowflake();
    provider.fetchedCredentials = true;

    expect(provider.getDefaultCredential()).not.toBeDefined();
    expect(provider.activeCredential).not.toBeDefined();
  });

  test('no crednetials loaded, key in storage', () => {
    localStore();
    const provider = new Snowflake();
    provider.fetchedCredentials = true;

    expect(provider.getDefaultCredential()).not.toBeDefined();
    expect(provider.activeCredential).not.toBeDefined();

    provider.init();
    expect(provider.activeCredential).not.toBeDefined();
  });

  test('credentials loaded, no key in storage', () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    expect(provider.getDefaultCredential()).not.toBeDefined();
    expect(provider.activeCredential).not.toBeDefined();

    provider.init();
    expect(provider.activeCredential).not.toBeDefined();
  });

  test('credentials loaded, invalid key in storage', () => {
    localStore('invalid', 'invalid');
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    expect(provider.getDefaultCredential()).not.toBeDefined();
    expect(provider.activeCredential).not.toBeDefined();

    provider.init();
    expect(provider.activeCredential).not.toBeDefined();
  });

  test('credentials loaded, valid key in storage', () => {
    localStore();
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    const uid = provider.credentials[1].uid;
    expect(provider.getDefaultCredential()).toBe(uid);

    // active credential will not be set by constructor
    // due to order of loading operations
    expect(provider.activeCredential).not.toBeDefined();

    provider.init();
    expect(provider.activeCredential).toBe(uid);
  });
});

describe('Snowflake credential uid resolution', () => {
  test('no credentials loaded, no arguments supplied', () => {
    const provider = new Snowflake();
    provider.fetchedCredentials = true;

    expect(provider.getSnowflakeCredUid()).not.toBeDefined();
  });

  test('no credentials loaded, arguments supplied', () => {
    const provider = new Snowflake();
    provider.fetchedCredentials = true;

    expect(provider.getSnowflakeCredUid('account')).not.toBeDefined();
    expect(provider.getSnowflakeCredUid('account', 'role')).not.toBeDefined();
  });

  test('credentials loaded, no arguments supplied', () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    expect(provider.getSnowflakeCredUid()).not.toBeDefined();
  });

  test('credentials loaded, invalid account supplied', () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    expect(provider.getSnowflakeCredUid('account')).not.toBeDefined();
    expect(provider.getSnowflakeCredUid('account', 'role')).not.toBeDefined();
  });

  test('credentials loaded, valid account supplied, no role supplied', () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    expect(provider.getSnowflakeCredUid('posit-software-pbc-dev')).not.toBeDefined();
    expect(provider.getSnowflakeCredUid('posit-software-pbc')).not.toBeDefined();
  });

  test('credentials loaded, valid account supplied, empty role supplied', () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    // this is the default role for the account
    expect(provider.getSnowflakeCredUid('posit-software-pbc-dev', '')).toBe('snowflake-role-0');
    expect(provider.getSnowflakeCredUid('posit-software-pbc', '')).toBe('snowflake-role-2');
  });

  test('credentials loaded, valid account supplied, invalid role supplied', () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    expect(provider.getSnowflakeCredUid('posit-software-pbc-dev', 'role')).not.toBeDefined();
    expect(provider.getSnowflakeCredUid('posit-software-pbc', 'role')).not.toBeDefined();
  });

  test('credentials loaded, valid account supplied, valid role supplied', () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();

    expect(provider.getSnowflakeCredUid('posit-software-pbc-dev', 'DEVELOPER')).toBe('snowflake-role-1');
    expect(provider.getSnowflakeCredUid('posit-software-pbc', 'DEVELOPER')).toBe('snowflake-role-3');
  });
});


