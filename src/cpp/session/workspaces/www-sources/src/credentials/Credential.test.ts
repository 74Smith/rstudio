import { WorkbenchOAuthClient, OauthClientFailure, OauthClientSuccess } from '../client/WorkbenchOAuthClient';
import { Credential } from './Credential';

type TestCredential = { id: string, authenticated?: boolean, oauth_client?: WorkbenchOAuthClient | null };
const testCredentials = () => (
  [ { id: 'role1' }, { id: 'role2' } ]
);

beforeEach(() => {
  window.localStorage.clear();
});

test('credential provider works without default credential', () => {
  const provider = new Credential<string>('credential');

  expect(provider.defaultCredential).not.toBeDefined();
  expect(provider.activeCredential).not.toBeDefined();
});

test('credential provider loads default credential from local storage', () => {
  window.localStorage.setItem('credential', 'test');
  const provider = new Credential<string>('credential');

  expect(provider.defaultCredential).toBe('test');
  expect(provider.activeCredential).toBe('test');
});

describe('credential provider gets default credential from loaded credentials', () => {
  test('credential is string', () => {
    const provider = new Credential<string>('credential');
    provider.fetchedCredentials = true;
    provider.credentials = [ 'role1', 'role2' ];

    expect(provider.getDefaultCredential()).toBe('role1');
    expect(provider.activeCredential).not.toBeDefined();

    // init will update activeCredential to default
    // if one isn't already set
    provider.init();
    expect(provider.activeCredential).toBe('role1');
  });

  describe('credential is object', () => {
    test('credential has valid credentialKey', () => {
      const provider = new Credential<TestCredential>('credential', 'id');
      provider.fetchedCredentials = true;
      provider.credentials = testCredentials();

      expect(provider.getDefaultCredential()).toBe('role1');
      expect(provider.activeCredential).not.toBeDefined();

      provider.init();
      expect(provider.activeCredential).toBe('role1');
    });

    test('credential has invalid credentialKey', () => {
      // eslint-disable-next-line
      // @ts-ignore
      const provider = new Credential<TestCredential>('credential', 'invalidKey');
      provider.fetchedCredentials = true;
      provider.credentials = testCredentials();

      expect(provider.getDefaultCredential()).not.toBeDefined();
      expect(provider.activeCredential).not.toBeDefined();

      provider.init();
      expect(provider.activeCredential).not.toBeDefined();
    });

    test('credential has blank credentialKey', () => {
      const provider = new Credential<TestCredential>('credential');
      provider.fetchedCredentials = true;
      provider.credentials = testCredentials();

      expect(provider.getDefaultCredential()).not.toBeDefined();
      expect(provider.activeCredential).not.toBeDefined();

      provider.init();
      expect(provider.activeCredential).not.toBeDefined();
    });
  });
});

test('credential provider sets default credential - including local storage', () => {
  const provider = new Credential<string>('credential');

  provider.setDefaultCredential('test');
  expect(provider.defaultCredential).toBe('test');
  expect(window.localStorage.getItem('credential')).toBe('test');
});

describe('credential provider sets active credential', () => {
  test('credential is defined', async () => {
    const provider = new Credential<string>('credential');

    const setCredential = provider.waitFor('set-active-credential'); 
    provider.setActiveCredential('test');

    const [ credential ] = await setCredential;
    expect(credential).toBe('test');
    expect(provider.activeCredential).toBe('test');
  });

  test('credential is undefined', async () => {
    const provider = new Credential<string>('credential');

    const setCredential = provider.waitFor('set-active-credential'); 
    const setUse = provider.waitFor('set-use-credential');
    provider.setActiveCredential();

    const [ credential ] = await setCredential;
    const [ use ] = await setUse;
    expect(credential).not.toBeDefined();
    expect(use).toBe(false);
    expect(provider.activeCredential).not.toBeDefined();
    expect(provider.use).toBe(false);
  });

  test('credential cannot be used', async () => {
    // it will still set the credential, but use will be false
    const provider = new Credential<TestCredential>('credential');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].authenticated = false;

    const setCredential = provider.waitFor('set-active-credential'); 
    const setUse = provider.waitFor('set-use-credential');
    provider.setActiveCredential('role1');

    const [ credential ] = await setCredential;
    const [ use ] = await setUse;
    expect(credential).toBe('role1');
    expect(use).toBe(false);
    expect(provider.activeCredential).toBe('role1');
    expect(provider.use).toBe(false);
  });
});

describe('credential provider sets use credential', () => {
  test('use is true, provider has no credentials', async () => {
    // with no credentials, the canUse function will always return false
    // preventing the use of this provider
    const provider = new Credential<string>('credential');

    const setCredential = provider.waitFor('set-active-credential'); 
    const setUse = provider.waitFor('set-use-credential');
    provider.setUseCredential(true);

    const [ credential ] = await setCredential;
    const [ use ] = await setUse;
    expect(credential).not.toBeDefined();
    expect(use).toBe(false);
    expect(provider.activeCredential).not.toBeDefined();
    expect(provider.use).toBe(false);
  });

  describe('use is true, provider has credentials but no active credential', () => {
    test('credential is string', async () => {
    // with no active credential, this should pick the first available usable credential
      const provider = new Credential<string>('credential');
      provider.fetchedCredentials = true;
      provider.credentials = [ 'role1', 'role2' ];

      const setCredential = provider.waitFor('set-active-credential'); 
      const setUse = provider.waitFor('set-use-credential');
      provider.setUseCredential(true);

      const [ credential ] = await setCredential;
      const [ use ] = await setUse;
      expect(credential).toBe('role1');
      expect(use).toBe(true);
      expect(provider.activeCredential).toBe('role1');
      expect(provider.use).toBe(true);
    });

    describe('credential is object', () => {
      test('one valid credential', async () => {
        // with no active credential, this should pick the first available usable credential
        const provider = new Credential<TestCredential>('credential', 'id');
        provider.fetchedCredentials = true;
        provider.credentials = testCredentials();
        provider.credentials[0].authenticated = false;

        const setCredential = provider.waitFor('set-active-credential'); 
        const setUse = provider.waitFor('set-use-credential');
        provider.setUseCredential(true);

        const [ credential ] = await setCredential;
        const [ use ] = await setUse;
        expect(credential).toBe('role2');
        expect(use).toBe(true);
        expect(provider.activeCredential).toBe('role2');
        expect(provider.use).toBe(true);
      });

      test('no valid credentials', async () => {
        // with no active credential, this should pick the first available usable credential
        const provider = new Credential<TestCredential>('credential', 'id');
        provider.fetchedCredentials = true;
        provider.credentials = testCredentials();
        provider.credentials[0].authenticated = false;
        provider.credentials[1].authenticated = false;

        const setCredential = provider.waitFor('set-active-credential'); 
        const setUse = provider.waitFor('set-use-credential');
        provider.setUseCredential(true);

        const [ credential ] = await setCredential;
        const [ use ] = await setUse;
        expect(credential).not.toBeDefined();
        expect(use).toBe(false);
        expect(provider.activeCredential).not.toBeDefined();
        expect(provider.use).toBe(false);
      });

      test('specify new credential', async () => {
        // with no active credential, this should pick the first available usable credential
        const provider = new Credential<TestCredential>('credential', 'id');
        provider.fetchedCredentials = true;
        provider.credentials = testCredentials();

        const setCredential = provider.waitFor('set-active-credential'); 
        const setUse = provider.waitFor('set-use-credential');
        provider.setUseCredential(true, 'role2');

        const [ credential ] = await setCredential;
        const [ use ] = await setUse;
        expect(credential).toBe('role2');
        expect(use).toBe(true);
        expect(provider.activeCredential).toBe('role2');
        expect(provider.use).toBe(true);
      });
    });
  });

  describe('use is false, provider has credentials but no active credential', () => {
    test('credential is string', async () => {
    // with no active credential, this should pick the first available usable credential
      const provider = new Credential<string>('credential');
      provider.fetchedCredentials = true;
      provider.credentials = [ 'role1', 'role2' ];

      const setCredential = provider.waitFor('set-active-credential'); 
      const setUse = provider.waitFor('set-use-credential');
      provider.setUseCredential(false);

      const [ credential ] = await setCredential;
      const [ use ] = await setUse;
      expect(credential).not.toBeDefined();
      expect(use).toBe(false);
      expect(provider.activeCredential).not.toBeDefined();
      expect(provider.use).toBe(false);
    });

    test('credential is object', async () => {
      const provider = new Credential<TestCredential>('credential', 'id');
      provider.fetchedCredentials = true;
      provider.credentials = testCredentials();

      const setCredential = provider.waitFor('set-active-credential'); 
      const setUse = provider.waitFor('set-use-credential');
      provider.setUseCredential(false);

      const [ credential ] = await setCredential;
      const [ use ] = await setUse;
      expect(credential).not.toBeDefined();
      expect(use).toBe(false);
      expect(provider.activeCredential).not.toBeDefined();
      expect(provider.use).toBe(false);
    });

    test('specifying new credential should still change activeCredential', async () => {
      const provider = new Credential<TestCredential>('credential', 'id');
      provider.fetchedCredentials = true;
      provider.credentials = testCredentials();

      const setCredential = provider.waitFor('set-active-credential'); 
      const setUse = provider.waitFor('set-use-credential');
      provider.setUseCredential(false, 'role1');

      const [ credential ] = await setCredential;
      const [ use ] = await setUse;
      expect(credential).toBe('role1');
      expect(use).toBe(false);
      expect(provider.activeCredential).toBe('role1');
      expect(provider.use).toBe(false);
    });
  });

  test('use is true, active credential cannot be used or authenticated', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].authenticated = false;
    provider.activeCredential = 'role1';

    const setCredential = provider.waitFor('set-active-credential'); 
    const setUse = provider.waitFor('set-use-credential');
    provider.setUseCredential(true);

    const [ credential ] = await setCredential;
    const [ use ] = await setUse;
    expect(credential).toBe('role1');
    expect(use).toBe(false);
    expect(provider.activeCredential).toBe('role1');
    expect(provider.use).toBe(false);
  });

  test('use is true, active credential can be authenticated', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].authenticated = false;
    provider.credentials[0].oauth_client = null;
    provider.activeCredential = 'role1';

    expect(provider.canAuthenticate()).toBe(true);

    const setCredential = provider.waitFor('set-active-credential'); 
    const setUse = provider.waitFor('set-use-credential');
    provider.setUseCredential(true);

    const [ credential ] = await setCredential;
    const [ use ] = await setUse;
    expect(credential).toBe('role1');
    expect(use).toBe(false);
    expect(provider.activeCredential).toBe('role1');
    expect(provider.use).toBe(false);
  });

});

describe('get credential', () => {
  test('provider has no credentials, no active credential', () => {
    const provider = new Credential<string>('credential');

    let [ index, credential ] = provider.getCredential();
    expect(index).toBe(-1);
    expect(credential).not.toBeDefined();

    [ index, credential ] = provider.getCredential('');
    expect(index).toBe(-1);
    expect(credential).not.toBeDefined();

    [ index, credential ] = provider.getCredential('role1');
    expect(index).toBe(-1);
    expect(credential).not.toBeDefined();
  });

  describe('credential is string', () => {
    test('provider has credentials, no active credential', () => {
      const provider = new Credential<string>('credential');
      provider.fetchedCredentials = true;
      provider.credentials = [ 'role1', 'role2' ];

      let [ index, credential ] = provider.getCredential();
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();

      [ index, credential ] = provider.getCredential('');
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();

      [ index, credential ] = provider.getCredential('role1');
      expect(index).toBe(0);
      expect(credential).toBe('role1');

      [ index, credential ] = provider.getCredential('role2');
      expect(index).toBe(1);
      expect(credential).toBe('role2');

      [ index, credential ] = provider.getCredential('role3');
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();
    });

    test('provider has credentials, active credential', () => {
      const provider = new Credential<string>('credential');
      provider.fetchedCredentials = true;
      provider.credentials = [ 'role1', 'role2' ];
      provider.activeCredential = 'role1';

      let [ index, credential ] = provider.getCredential();
      expect(index).toBe(0);
      expect(credential).toBe('role1');

      [ index, credential ] = provider.getCredential('');
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();
    });
  });

  describe('credential is object', () => {
    test('provider has credentials, no active credential', () => {
      const provider = new Credential<TestCredential>('credential', 'id');
      provider.fetchedCredentials = true;
      provider.credentials = testCredentials();

      let [ index, credential ] = provider.getCredential();
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();

      [ index, credential ] = provider.getCredential('');
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();

      [ index, credential ] = provider.getCredential('role1');
      expect(index).toBe(0);
      expect(credential).toBe(provider.credentials[0]);

      [ index, credential ] = provider.getCredential('role2');
      expect(index).toBe(1);
      expect(credential).toBe(provider.credentials[1]);

      [ index, credential ] = provider.getCredential('role3');
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();
    });
    test('provider has credentials, active credential', () => {
      const provider = new Credential<TestCredential>('credential', 'id');
      provider.fetchedCredentials = true;
      provider.credentials = testCredentials();
      provider.activeCredential = 'role1';

      let [ index, credential ] = provider.getCredential();
      expect(index).toBe(0);
      expect(credential).toBe(provider.credentials[0]);

      [ index, credential ] = provider.getCredential('');
      expect(index).toBe(-1);
      expect(credential).not.toBeDefined();
    });
  });
});

describe('sign in', () => {
  test('no credentials, no credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');

    expect(await provider.signIn()).not.toBeDefined();
    expect(provider.pendingSignIns.size).toBe(0);
    expect(provider.pending()).toBe(false);
  });

  test('no credentials, valid credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');

    expect(await provider.signIn('role1')).not.toBeDefined();
    expect(provider.pendingSignIns.size).toBe(0);
    expect(provider.pending()).toBe(false);
  });

  test('has credentials, no credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();

    expect(await provider.signIn()).not.toBeDefined();
    expect(provider.pendingSignIns.size).toBe(0);
    expect(provider.pending()).toBe(false);
  });

  test('has credentials, invalid credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();

    expect(await provider.signIn('role3')).not.toBeDefined();
    expect(provider.pendingSignIns.size).toBe(0);
    expect(provider.pending()).toBe(false);
  });

  test('has credentials, valid credential specified, successful', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].oauth_client = new OauthClientSuccess();

    const checkEvents = [
      provider.waitFor('start-sign-in'),
      provider.waitFor('credentials'),
      provider.waitFor('end-sign-in')
    ];

    const response = provider.signIn('role1');
    expect(provider.pending('role1')).toBe(true);
    expect(provider.pendingSignIns.size).toBe(1);
    const result = await response;
    // all of these events must fire in a successful sign in
    // otherwise the test will timeout
    await Promise.all(checkEvents);

    expect(result).toBe('fake token');
    expect(provider.pending('role1')).toBe(false);
    expect(provider.pendingSignIns.size).toBe(0);
    expect(provider.credentials[0].authenticated).toBe(true);
  }, 200);

  test('has credentials, valid credential specified, unsuccessful', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].oauth_client = new OauthClientFailure();

    const checkEvents = [
      provider.waitFor('error'),
      provider.waitFor('start-sign-in'),
      provider.waitFor('credentials'),
      provider.waitFor('end-sign-in')
    ];

    let result: string | undefined;
    try {
      const response = provider.signIn('role1');
      expect(provider.pending('role1')).toBe(true);
      expect(provider.pendingSignIns.size).toBe(1);
      result = await response;
    } catch (err) {
      expect((err as Error).message).toBe('fake error');
    }
    // all of these events must fire in a successful sign in
    // otherwise the test will timeout
    const [ [ error ] ] = await Promise.all(checkEvents);

    expect(result).not.toBeDefined();
    expect(error).toBe('fake error');
    expect(provider.pending('role1')).toBe(false);
    expect(provider.pendingSignIns.size).toBe(0);
    expect(provider.credentials[0].authenticated).toBe(false);
  }, 200);
});

describe('cancel sign in', () => {
  test('has credentials, no credential specified', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].oauth_client = new OauthClientSuccess();

    provider.signIn('role1'); 
    expect(provider.pending('role1')).toBe(true); 
    expect(provider.pendingSignIns.size).toBe(1);

    provider.cancelSignIn();
    expect(provider.pending('role1')).toBe(true);
    expect(provider.pendingSignIns.size).toBe(1);
  });

  test('has credentials, invalid credential specified', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].oauth_client = new OauthClientSuccess();

    provider.signIn('role1'); 
    expect(provider.pending('role1')).toBe(true); 
    expect(provider.pendingSignIns.size).toBe(1);

    provider.cancelSignIn('role3');
    expect(provider.pending('role1')).toBe(true);
    expect(provider.pendingSignIns.size).toBe(1);
  });

  test('has credentials, valid credential specified', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].oauth_client = new OauthClientFailure();

    // canceling a sign in should also fire the following events
    // there also should be no error fired from the failure client
    const checkEvents = [
      provider.waitFor('credentials'),
      provider.waitFor('end-sign-in')
    ];

    provider.signIn('role1'); 
    expect(provider.pending('role1')).toBe(true); 
    expect(provider.pendingSignIns.size).toBe(1);

    provider.cancelSignIn('role1');
    await Promise.all(checkEvents);
    expect(provider.pending('role1')).toBe(false);
    expect(provider.pendingSignIns.size).toBe(0);
  });
});

describe('sign out', () => {
  test('no credentials, no credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    expect(await provider.signOut()).not.toBeDefined();
  });

  test('no credentials, valid credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    expect(await provider.signOut('role1')).not.toBeDefined();
  });

  test('has credentials, no credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();

    expect(await provider.signOut()).not.toBeDefined();
  });

  test('has credentials, invalid credential specified ', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();

    expect(await provider.signOut('role3')).not.toBeDefined();
  });

  test('has credentials, valid credential specified, successful', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].oauth_client = new OauthClientSuccess();
    provider.credentials[0].authenticated = true;

    const checkEvents = [
      provider.waitFor('signed-out'),
      provider.waitFor('credentials'),
    ];

    await provider.signOut('role1');
    await Promise.all(checkEvents);

    expect(provider.credentials[0].authenticated).toBe(false);
  }, 200);

  test('has credentials, valid credential specified, unsuccessful', async () => {
    const provider = new Credential<TestCredential>('credential', 'id');
    provider.fetchedCredentials = true;
    provider.credentials = testCredentials();
    provider.credentials[0].oauth_client = new OauthClientFailure();
    provider.credentials[0].authenticated = true;

    const checkEvents = [
      provider.waitFor('error'),
      provider.waitFor('credentials'),
    ];

    await provider.signOut('role1');
    const [ [ error ] ] = await Promise.all(checkEvents);

    expect(error).toBe('fake error');
    expect(provider.credentials[0].authenticated).toBe(false);
  }, 200);
});
