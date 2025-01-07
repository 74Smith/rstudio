import React from 'react';
import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { OAuthControl } from './OAuthControl';
import { Credential } from './Credential';
import { WorkbenchOAuthClient } from '../client/WorkbenchOAuthClient';
import { Deferred } from '../client/Deferred';

type TestCredential = { id: string, authenticated?: boolean, oauth_client?: WorkbenchOAuthClient | null };
const testCredentials = (): TestCredential[] => (
  [ { id: 'role1', authenticated: false, oauth_client: null },
    { id: 'role2', authenticated: false, oauth_client: null } ]
);

function newProvider() : Credential<TestCredential> {
  const provider = new Credential<TestCredential>('credential', 'id');
  provider.providerName = 'Posit';
  provider.credentials = testCredentials();
  return provider;
}

test('smoke test', () => {
  const provider = newProvider();
  render(<OAuthControl 
    title={ 'Role 1' } 
    provider={ provider } 
    credentialId={ provider.credentials[0].id }
  />);
});

test('renders credential name', () => {
  const provider = newProvider();
  const output = render(<OAuthControl 
    title={ 'Role 1' } 
    provider={ provider } 
    credentialId={ provider.credentials[0].id }
  />);

  const title = output.container.querySelector('.oauth-control-title');

  expect(title).toHaveTextContent('Role 1');
});

describe('authentication action button states', () => {
  test('credential cannot auth, does not show auth action button', () => {
    const provider = newProvider();
    delete provider.credentials[0].oauth_client;
    const output = render(<OAuthControl 
      title={ 'Role 1' } 
      provider={ provider } 
      credentialId={ provider.credentials[0].id }
    />);

    const button = output.container.querySelector('button[data-action="sign-in"]');

    expect(button).toBeNull();
  });

  describe('credential can auth', () => {
    test('show sign-in action', () => {
      const provider = newProvider();
      const output = render(<OAuthControl 
        title={ 'Role 1' } 
        provider={ provider } 
        credentialId={ provider.credentials[0].id }
      />);

      const button = output.container.querySelector('button[data-action="sign-in"]');

      expect(button).toHaveTextContent('Sign In');
    });

    test('show cancel action', () => {
      const provider = newProvider();
      provider.pendingSignIns.set(provider.credentials[0].id, new Deferred());
      const output = render(<OAuthControl 
        title={ 'Role 1' } 
        provider={ provider } 
        credentialId={ provider.credentials[0].id }
      />);

      const signInButton = output.container.querySelector('button[data-action="sign-in"]');

      expect(signInButton).toHaveTextContent('Signing In...');
      expect(signInButton).toBeDisabled();

      const cancelButton = output.container.querySelector('button[data-action="cancel-sign-in"]');
      expect(cancelButton).not.toBeNull();
    });

    test('show sign-out action', () => {
      const provider = newProvider();
      provider.credentials[0].authenticated = true;
      const output = render(<OAuthControl 
        title={ 'Role 1' } 
        provider={ provider } 
        credentialId={ provider.credentials[0].id }
      />);

      const button = output.container.querySelector('button[data-action="sign-out"]');

      expect(button).toHaveTextContent('Sign Out');
    });
  });
});

describe('responds to events', () => {
  test('start-sign-in event, displays "Signing In..." (disabled)', async () => {
    const provider = newProvider();
    const output = render(
      <OAuthControl
        title={ 'Role 1' }
        provider={ provider }
        credentialId={ provider.credentials[0].id }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Sign In');
    expect(signInBtn).not.toBeDisabled();

    const signIn = new Deferred<string>();
    provider.pendingSignIns.set(provider.credentials[0].id, signIn);

    const started = provider.waitFor('start-sign-in');
    await act(async () => {
      provider.fire('start-sign-in', provider.credentials[0]);
      await started;
    });

    expect(signInBtn).toHaveTextContent('Signing In...');
    expect(signInBtn).toBeDisabled();

  });

  test('responds to start-sign-in event, displays cancel sign in button', async () => {
    const provider = newProvider();
    const output = render(
      <OAuthControl
        title={ 'Role 1' }
        provider={ provider }
        credentialId={ provider.credentials[0].id }
      />
    );

    let cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).toBeNull();

    const signIn = new Deferred<string>();
    provider.pendingSignIns.set(provider.credentials[0].id, signIn);

    const started = provider.waitFor('start-sign-in');
    await act(async () => {
      provider.fire('start-sign-in', provider.credentials[0]);
      await started;
    });

    cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).not.toBeNull();
  });

  describe('responds to end-sign-in-event', () => {
    test('instance not authed, displays "Sign In"', async () => {
      const provider = newProvider();
      const signIn = new Deferred<string>();
      provider.pendingSignIns.set(provider.credentials[0].id, signIn);

      const output = render(
        <OAuthControl
          title={ 'Role 1' }
          provider={ provider }
          credentialId={ provider.credentials[0].id }
        />
      );

      const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
      expect(signInBtn).not.toBeNull();

      expect(signInBtn).toHaveTextContent('Signing In...');
      expect(signInBtn).toBeDisabled();

      const ended = provider.waitFor('end-sign-in');
      await act(async () => {
        provider.pendingSignIns.delete(provider.credentials[0].id);
        provider.fire('end-sign-in', provider.credentials[0]);
        await ended;
      });

      expect(signInBtn).toHaveTextContent('Sign In');
      expect(signInBtn).not.toBeDisabled();
    });

    test('authed, displays "Sign Out"', async () => {
      const provider = newProvider();
      const signIn = new Deferred<string>();
      provider.pendingSignIns.set(provider.credentials[0].id, signIn);

      const output = render(
        <OAuthControl
          title={ 'Role 1' }
          provider={ provider }
          credentialId={ provider.credentials[0].id }
        />
      );

      const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
      expect(signInBtn).not.toBeNull();

      expect(signInBtn).toHaveTextContent('Signing In...');
      expect(signInBtn).toBeDisabled();

      const ended = provider.waitFor('end-sign-in');
      const credentials = provider.waitFor('credentials');
      await act(async () => {
        provider.pendingSignIns.delete(provider.credentials[0].id);
        provider.credentials[0].authenticated = true;
        provider.fire('end-sign-in', provider.credentials[0], true);
        provider.fire('credentials', provider.credentials);
        await ended;
        await credentials;
      });

      expect(signInBtn).toHaveTextContent('Sign Out');
      expect(signInBtn).not.toBeDisabled();
    });

    test('hides cancel sign in option', async () => {
      const provider = newProvider();
      const signIn = new Deferred<string>();
      provider.pendingSignIns.set(provider.credentials[0].id, signIn);

      const output = render(
        <OAuthControl
          title={ 'Role 1' }
          provider={ provider }
          credentialId={ provider.credentials[0].id }
        />
      );

      let cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
      expect(cancelSignInBtn).not.toBeNull();
    
      const ended = provider.waitFor('end-sign-in');
      await act(async () => {
        provider.pendingSignIns.delete(provider.credentials[0].id);
        provider.fire('end-sign-in', provider.credentials[0]);
        await ended;
      });

      cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');

      expect(cancelSignInBtn).toBeNull();
    });
  });
});

describe('error rendering', () => {
  test('skips error if no credentialId is passed in error event', async () => {
    const provider = newProvider();
    const output = render(<OAuthControl 
      title={ 'Role 1' } 
      provider={ provider } 
      credentialId={ provider.credentials[0].id }
    />);

    const error = provider.waitFor('error'); 

    await act(async () => {
      provider.fire('error', 'error message');
      await error;
    });

    const errorEl = output.container.querySelector('.decoration.error');
    expect(errorEl).toBeNull();
  });

  test('skips error if credentialId does not match self', async () => {
    const provider = newProvider();
    const output = render(<OAuthControl 
      title={ 'Role 1' } 
      provider={ provider } 
      credentialId={ provider.credentials[0].id }
    />);

    const error = provider.waitFor('error'); 

    await act(async () => {
      provider.fire('error', 'error message', 'role2');
      await error;
    });

    const errorEl = output.container.querySelector('.decoration.error');
    expect(errorEl).toBeNull();
  });

  test('renders error if credentialId matches self', async () => {
    const provider = newProvider();
    const output = render(<OAuthControl 
      title={ 'Role 1' } 
      provider={ provider } 
      credentialId={ provider.credentials[0].id }
    />);

    const error = provider.waitFor('error'); 

    await act(async () => {
      provider.fire('error', 'error message', provider.credentials[0].id);
      await error;
    });

    const errorEl = output.container.querySelector('.decoration.error');
    expect(errorEl).toHaveTextContent('error message');
  });

});

