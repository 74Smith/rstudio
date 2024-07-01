import React from 'react';
import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { CredentialSelection } from './CredentialSelection';
import LauncherClient from '../launcher/LauncherClient';
import { testInstances } from './Databricks';
import { testRoles } from './Snowflake';
import { Deferred } from '../client/Deferred';
import userEvent from '@testing-library/user-event';
import { OauthClientSuccess } from '../client/WorkbenchOAuthClient';

test('Credential selection smoke test', () => {
  render(<CredentialSelection/>);
});

test('Hidden when providers have no credentials', () => {
  const output = render(<CredentialSelection/>);

  expect(output.container).toBeEmptyDOMElement();
});

test('Visible when providers have credentials', () => {
  const launcherClient = new LauncherClient({});
  launcherClient.aws.credentials = [ 'role1', 'role2' ];

  const output = render(
    <CredentialSelection launcherClient={ launcherClient }/>
  );

  expect(output.container).not.toBeEmptyDOMElement();
});


describe('Credential selection button visibility', () => {
  test('Show AWS when AWS credentials are available', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.aws.credentials = [ 'role1', 'role2' ];

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const awsButton = output.container.querySelector('#aws-credential-selection');
    expect(awsButton).toBeVisible();
    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(1);
  });
  test('Show Databricks when Databricks credentials are available', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).toBeVisible();
    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(1);
  });
  test('Show Snowflake when Snowflake credentials are available', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.snowflake.credentials = testRoles();

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const snowflakeButton = output.container.querySelector('#snowflake-credential-selection');
    expect(snowflakeButton).toBeVisible();
    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(1);
  });

  test('All visible at once', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.aws.credentials = [ 'role1', 'role2' ];
    launcherClient.databricks.credentials = testInstances();
    launcherClient.snowflake.credentials = testRoles();

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    expect(output.container.querySelector('.credential-selection')?.childElementCount).toBe(3);
  });
});

describe('Credential selection button states', () => {
  test('Credentials available, active is signed out', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).toHaveClass('not-signed-in');
    expect(databricksButton).not.toHaveClass('active');
    expect(databricksButton).not.toHaveAttribute('aria-pressed');
    expect(databricksButton?.getAttribute('aria-label')?.includes('Not signed in')).toBe(true);
  });

  test('Credentials available, active is signed in but disabled', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).not.toHaveClass('not-signed-in');
    expect(databricksButton).not.toHaveClass('active');
    expect(databricksButton).toHaveAttribute('aria-pressed', 'false');
    expect(databricksButton?.getAttribute('aria-label')?.includes('Disabled')).toBe(true);
  });

  test('Credentials available, active is pending', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.pendingSignIns.set(launcherClient.databricks.credentials[0].url, new Deferred<string>());
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).not.toHaveClass('active');
    expect(databricksButton).not.toHaveAttribute('aria-pressed');
    expect(databricksButton?.getAttribute('aria-label')?.includes('Pending')).toBe(true);
  });

  test('Credentials available, active is enabled', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;
    launcherClient.databricks.use = true;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).toHaveClass('active');
    expect(databricksButton).toHaveAttribute('aria-pressed', 'true');
    expect(databricksButton?.getAttribute('aria-label')?.includes('Enabled')).toBe(true);
  });

  test('Credentials available, active does not exist', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = 'does-not-exist'; 
    launcherClient.databricks.use = true;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).not.toHaveClass('active');
    expect(databricksButton).not.toHaveAttribute('aria-pressed');
    expect(databricksButton?.getAttribute('aria-label')?.includes('invalid')).toBe(true);
  });
});

describe('Credential selection button actions', () => {
  // state transitions are tested directly in Credential.test.ts
  test('Credentials available, active is signed out, attempts to sign in', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;
    launcherClient.databricks.signIn = jest.fn();

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    userEvent.click(databricksButton!);

    expect(launcherClient.databricks.signIn).toHaveBeenCalledWith(launcherClient.databricks.credentials[0].url);
  });

  test('Credentials available, active is signed in but disabled, enables credential', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');

    act(() => {
      userEvent.click(databricksButton!);
    });

    expect(launcherClient.databricks.use).toBe(true);
    expect(launcherClient.databricks.activeCredential).toBe(launcherClient.databricks.credentials[0].url);
  });

  test('Credentials available, active is pending, clicking does not change state', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.pendingSignIns.set(launcherClient.databricks.credentials[0].url, new Deferred<string>());
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');

    act(() => {
      userEvent.click(databricksButton!);
    });

    expect(launcherClient.databricks.use).toBe(false);
    expect(launcherClient.databricks.activeCredential).toBe(launcherClient.databricks.credentials[0].url);
  });

  test('Credentials available, active is enabled, disables active', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;
    launcherClient.databricks.use = true;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');

    act(() => {
      userEvent.click(databricksButton!);
    });

    expect(launcherClient.databricks.use).toBe(false);
    expect(launcherClient.databricks.activeCredential).toBe(launcherClient.databricks.credentials[0].url);
  });

  test('Credentials available, active does not exist, clicking does not change state', () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = 'does-not-exist'; 

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');

    act(() => {
      userEvent.click(databricksButton!);
    });

    expect(launcherClient.databricks.use).toBe(false);
    expect(launcherClient.databricks.activeCredential).toBe('does-not-exist');
  });
});

describe('Credential selection button responds to events', () => {
  test('No initial credentials, credentials updated', async () => {
    const launcherClient = new LauncherClient({});

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    let databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).toBeNull();

    const credentials = launcherClient.databricks.waitFor('credentials');

    await act(async () => {
      launcherClient.databricks.credentials = testInstances();
      launcherClient.databricks.fire('credentials', launcherClient.databricks.credentials);
      await credentials;
    });

    databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton).not.toBeNull();
  });

  test('Set use credential enabled', async () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');

    const setUse = launcherClient.databricks.waitFor('set-use-credential');

    await act(async () => {
      launcherClient.databricks.setUseCredential(true);
      await setUse;
    });

    expect(databricksButton).toHaveClass('active');
    expect(databricksButton).toHaveAttribute('aria-pressed', 'true');
  });

  test('Set use credential disabled', async () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');

    const setUse = launcherClient.databricks.waitFor('set-use-credential');

    await act(async () => {
      launcherClient.databricks.setUseCredential(false);
      await setUse;
    });

    expect(databricksButton).not.toHaveClass('active');
    expect(databricksButton).toHaveAttribute('aria-pressed', 'false');
  });

  test('Set active credential', async () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton?.getAttribute('aria-label')?.includes('invalid')).toBe(true);

    const setActive = launcherClient.databricks.waitFor('set-active-credential');

    await act(async () => {
      launcherClient.databricks.setActiveCredential(launcherClient.databricks.credentials[0].url);
      await setActive;
    });

    expect(databricksButton?.getAttribute('aria-label')?.includes('Disabled')).toBe(true);
    expect(databricksButton).toHaveAttribute('aria-pressed', 'false');
  });

  test('Sign in start', async () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');

    const startSignIn = launcherClient.databricks.waitFor('start-sign-in');

    await act(async () => {
      launcherClient.databricks.pendingSignIns.set(launcherClient.databricks.credentials[0].url, new Deferred<string>());
      launcherClient.databricks.fire('start-sign-in', launcherClient.databricks.credentials[0]);
      await startSignIn;
    });

    expect(databricksButton?.getAttribute('aria-label')?.includes('Pending')).toBe(true);
  });

  test('Sign in end', async () => {
    const launcherClient = new LauncherClient({});
    launcherClient.databricks.credentials = testInstances();
    launcherClient.databricks.credentials[0].authenticated = true;
    launcherClient.databricks.activeCredential = launcherClient.databricks.credentials[0].url;
    launcherClient.databricks.pendingSignIns.set(launcherClient.databricks.credentials[0].url, new Deferred<string>());

    const output = render(
      <CredentialSelection launcherClient={ launcherClient }/>
    );

    const databricksButton = output.container.querySelector('#databricks-credential-selection');
    expect(databricksButton?.getAttribute('aria-label')?.includes('Pending')).toBe(true);

    const endSignIn = launcherClient.databricks.waitFor('end-sign-in');

    await act(async () => {
      launcherClient.databricks.pendingSignIns.delete(launcherClient.databricks.credentials[0].url);
      launcherClient.databricks.fire('end-sign-in', launcherClient.databricks.credentials[0]);
      await endSignIn;
    });

    expect(databricksButton?.getAttribute('aria-label')?.includes('Pending')).toBe(false);
    expect(databricksButton?.getAttribute('aria-label')?.includes('Disabled')).toBe(true);
  });

});
