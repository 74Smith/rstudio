import { Deferred } from '../client/Deferred';
import { OauthClientFailure, OauthClientSuccess } from '../client/WorkbenchOAuthClient';
import { Snowflake, testRoles, testAccountsMap, toValidIdentifier } from './Snowflake';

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

describe('Snowflake identifier validation', () => {
  test('valid identifier, is unchanged', () => {
    expect(toValidIdentifier('_MY$ROLE123')).toBe('_MY$ROLE123');
  });

  test('quoted identifier, is unchanged', () => {
    expect(toValidIdentifier('"MY QUOTED ROLE"')).toBe('"MY QUOTED ROLE"');
  });

  test('empty identifier, is unchanged', () => {
    expect(toValidIdentifier('')).toBe('');
  });

  test('identifier with spaces, is quoted', () => {
    expect(toValidIdentifier('MY ROLE')).toBe('"MY ROLE"');
  });

  test('identifier with spaces and special characters, is quoted', () => {
    expect(toValidIdentifier('MY $$UPER."Dev" и ROLE')).toBe('"MY $$UPER."Dev" и ROLE"');
  });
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

    expect(provider.getDefaultCredential()).toBeDefined();
    expect(provider.activeCredential).not.toBeDefined();

    provider.init();
    expect(provider.activeCredential).toBeDefined();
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
    expect(provider.getSnowflakeCredUid('posit-software-pbc', '')).toBe('snowflake-role-3');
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
    expect(provider.getSnowflakeCredUid('posit-software-pbc', 'DEVELOPER')).toBe('snowflake-role-4');
  });
});

describe('Snowflake add role', () => {
  test('no csrfToken', async () => {
    const provider = new Snowflake();
    provider.fetchedCredentials = true;
    provider.newUid = jest.fn();

    provider.addRole('account', 'role');
    expect(provider.newUid).not.toHaveBeenCalled();
  });

  test('empty account', async () => {
    const provider = new Snowflake();
    provider.csrfToken = 'token';
    provider.fetchedCredentials = true;
    provider.newUid = jest.fn();

    const error = provider.waitFor('error');
    provider.addRole('', 'role');

    const [ errorString ] = await error;
    expect(errorString).toBeDefined();
    expect(provider.newUid).not.toHaveBeenCalled();
  });

  test('invalid account', async () => {
    const provider = new Snowflake();
    provider.csrfToken = 'token';
    provider.fetchedCredentials = true;
    provider.newUid = jest.fn();

    const error = provider.waitFor('error');
    provider.addRole('account', 'role');

    const [ errorString ] = await error;
    expect(errorString).toBeDefined();
    expect(provider.newUid).not.toHaveBeenCalled();
  });

  test('role uid already exists', async () => {
    const provider = new Snowflake(testAccountsMap());
    provider.csrfToken = 'token';
    provider.fetchedCredentials = true;
    provider.credentials = testRoles();
    provider.newUid = jest.fn();

    provider.addRole('posit-software-pbc-dev', '');
    provider.addRole('posit-software-pbc-dev', 'DEVELOPER');
    provider.addRole('posit-software-pbc', '');
    provider.addRole('posit-software-pbc', 'DEVELOPER');
    expect(provider.newUid).not.toHaveBeenCalled();
  });

  test('valid account, non-duplicate role, valid sign in', async () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.csrfToken = 'token';
    provider.credentials = testRoles();
    provider.use = true;
    provider.newUid = jest.fn(() => 'new-uid');

    const deferSignIn = new Deferred<string>();
    // pretend to sign in and register new role
    // we aren't testing signIn here
    provider.signIn = async () => {
      const result = await deferSignIn;
      const lastRole = provider.credentials.at(-1);
      if (lastRole) {
        lastRole.authenticated = true;
        lastRole.registered = true;
      }
      return result;
    };

    const credentials = provider.waitFor('credentials');
    const added = provider.waitFor('add-credential');
    const setUse = provider.waitFor('set-use-credential');

    provider.addRole('posit-software-pbc-dev', 'NEW_ROLE');

    await setUse;
    await credentials;
    expect(provider.newUid).toHaveBeenCalled();
    expect(provider.pendingAddRoles.size).toBe(1);
    expect(provider.credentials.at(-1)?.name).toBe('NEW_ROLE');
    expect(provider.credentials.at(-1)?.authenticated).toBe(false);
    expect(provider.credentials.at(-1)?.registered).toBe(false);
    expect(provider.credentials.length).toBe(6);

    deferSignIn.resolve('token');
    // expect not to time out here
    await added;

    // should clear pending add roles
    expect(provider.pendingAddRoles.size).toBe(0);
    expect(provider.credentials.length).toBe(6);
    expect(provider.use).toBe(false);
  });

  test('valid account, non-duplicate role, sign in failure', async () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.csrfToken = 'token';
    provider.credentials = testRoles();
    provider.newUid = jest.fn(() => 'new-uid');

    provider.signIn = async () => {
      provider.credentials.pop();
      return 'token';
    };

    const error = provider.waitFor('error');

    provider.addRole('posit-software-pbc-dev', 'NEW_ROLE');

    const [ message ] = await error;
    expect(message).toBe('Could not sign in to Snowflake role');
    expect(provider.credentials.length).toBe(5);
    expect(provider.pendingAddRoles.size).toBe(0);
  });

  test('valid account, non-duplicate role, unresolved name', async () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.csrfToken = 'token';
    provider.credentials = testRoles();

    provider.signIn = async () => {
      const lastRole = provider.credentials.at(-1);
      if (lastRole) {
        lastRole.name = '';
      }
      return 'token';
    };

    const error = provider.waitFor('error');

    provider.addRole('posit-software-pbc-dev', 'NEW_ROLE');

    const [ message ] = await error;
    expect(message).toBe('Could not resolve Snowflake role name');
    expect(provider.credentials.length).toBe(5);
    expect(provider.pendingAddRoles.size).toBe(0);
  });

  test('valid account, non-duplicate role, unregistered', async () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.csrfToken = 'token';
    provider.credentials = testRoles();
    provider.newUid = jest.fn(() => 'new-uid');

    provider.signIn = async () => {
      const lastRole = provider.credentials.at(-1);
      if (lastRole) {
        lastRole.registered = false;
      }
      return 'token';
    };

    const error = provider.waitFor('error');

    provider.addRole('posit-software-pbc-dev', 'NEW_ROLE');

    const [ message ] = await error;
    expect(message).toBe('Could not register new Snowflake role');
    expect(provider.credentials.length).toBe(5);
    expect(provider.pendingAddRoles.size).toBe(0);
  });
});

describe('sign out', () => {
  test('successful', async () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.csrfToken = 'token';
    provider.credentials = testRoles();
    provider.credentials[0].authenticated = true;
    provider.credentials[1].authenticated = true;

    const checkEvents = [
      provider.waitFor('signed-out'),
      provider.waitFor('credentials')
    ];

    await provider.signOut('snowflake-role-1', new OauthClientSuccess());
    await Promise.all(checkEvents);

    expect(provider.credentials[0].authenticated).toBe(false);
    expect(provider.credentials[1].authenticated).toBe(false);
  }, 200);

  test('unsuccessful', async () => {
    const provider = new Snowflake(testAccountsMap());
    provider.fetchedCredentials = true;
    provider.csrfToken = 'token';
    provider.credentials = testRoles();
    provider.credentials[0].authenticated = true;
    provider.credentials[1].authenticated = true;

    const checkEvents = [
      provider.waitFor('error'),
      provider.waitFor('credentials')
    ];

    await provider.signOut('snowflake-role-1', new OauthClientFailure());
    const [ [ error ] ] = await Promise.all(checkEvents);

    expect(error).toBe('fake error');
    // Sign out affects all roles under an account.
    expect(provider.credentials[0].authenticated).toBe(false);
    expect(provider.credentials[1].authenticated).toBe(false);
  }, 200);
});

describe('Snowflake OAuth scope parameter', () => {
  test('double-quoted role with spaces and special characters', () => {
    const provider = new Snowflake(testAccountsMap());
    expect(
      provider.prepareScopeParam('"MY $$UPER."Dev" и ROLE"'))
      .toBe('session:role-encoded:MY%20%24%24UPER.%22Dev%22%20%D0%B8%20ROLE');
  });

  test('unquoted role name', () => {
    const provider = new Snowflake(testAccountsMap());
    expect(provider.prepareScopeParam('MY_ROLE')).toBe('session:role:MY_ROLE');
  });

  test('empty role name', () => {
    const provider = new Snowflake(testAccountsMap());
    expect(provider.prepareScopeParam('')).toBe('session:role:');
  });

  test('empty double-quoted role name', () => {
    const provider = new Snowflake(testAccountsMap());
    expect(provider.prepareScopeParam('""')).toBe('session:role-encoded:');
  });
});


describe('Snowflake Role identifier from token scope', () => {
  test('token scope containing role with spaces and special characters', () => {
    const provider = new Snowflake(testAccountsMap());
    expect(
      provider.extractRoleFromScope('refresh_token session:role:MY $$UPER."Dev" и ROLE'))
      .toBe('"MY $$UPER."Dev" и ROLE"');
  });

  test('token scope containing regular role identifier', () => {
    const provider = new Snowflake(testAccountsMap());
    expect(provider.extractRoleFromScope('refresh_token session:role:MY_ROLE')).toBe('MY_ROLE');
  });
});
