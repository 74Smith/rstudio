import React from 'react';
import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { Databricks } from './Databricks';
import { DatabricksControl } from './DatabricksControl';
import { DatabricksInstance } from 'launcher/LauncherModel';
import { Deferred } from '../client/Deferred';
import userEvent from '@testing-library/user-event';

const testInstances = (): DatabricksInstance[] => ([
  {
    name: 'main',
    url: 'https://rstudio-partner-posit-default.cloud.databricks.com',
    authenticated: false,
    oauth_client: null
  },
  {
    name: 'aws',
    display_name: 'Example',
    url: 'https://my-databricks-instance.com',
    authenticated: false,
    oauth_client: null
  } 
]);

test('Databricks control smoke test', () => {
  render(<DatabricksControl/>);
});

test('Databricks control renders instances, client contains instances', () => {
  const databricks = new Databricks();
  databricks.credentials = testInstances();
  const output = render(
    <DatabricksControl
      databricks={ databricks }
    />
  );

  const select = output.container.querySelector('#rstudio_label_databricks_workspace');
  expect(select).not.toBeNull();

  const options = select?.children;
  expect(options).toHaveLength(2);
  expect(options?.item(0)).toHaveTextContent('Main (');
  expect(options?.item(1)).toHaveTextContent('Example (');
});

test('Databricks control renders instances, no initial instances, client updates instances after mount', async () => {
  const databricks = new Databricks();
  const output = render(
    <DatabricksControl
      databricks={ databricks }
    />
  );

  const select = output.container.querySelector('#rstudio_label_databricks_workspace');
  expect(select).not.toBeNull();

  const options = select?.children;
  expect(options).toHaveLength(0);

  databricks.credentials =  testInstances();
  const credentials = databricks.waitFor('credentials');

  await act(async () => {
    databricks.fire('credentials', databricks.credentials);
    await credentials;
  });

  expect(select).not.toBeNull();

  expect(options).toHaveLength(2);
  expect(options?.item(0)).toHaveTextContent('Main (');
  expect(options?.item(1)).toHaveTextContent('Example (');
});

test('Databricks control responds to changing roles', async () => {
  const databricks = new Databricks();
  databricks.credentials = testInstances();
  const output = render(
    <DatabricksControl
      databricks={ databricks }
    />
  );

  const select = output.container.querySelector('#rstudio_label_databricks_workspace');
  expect(select).not.toBeNull();

  const options = select?.children;
  expect(options).toHaveLength(2);
  expect(options?.item(0)).toHaveTextContent('Main (');
  expect(options?.item(1)).toHaveTextContent('Example (');

  databricks.credentials = [ ...databricks.credentials, { 
    name: 'new_ instance',
    display_name: 'New Instance',
    url: 'https://alternate-databricks-instance.com',
    authenticated: false,
    oauth_client: null
  } ];
  const credentials = databricks.waitFor('credentials');

  await act(async () => {
    databricks.fire('credentials', databricks.credentials);
    await credentials;
  });

  expect(select).not.toBeNull();
  expect(options).toHaveLength(3);
  expect(options?.item(2)).toHaveTextContent('New Instance');
});

test('Databricks control renders an error', async () => {
  const databricks = new Databricks();
  const output = render(
    <DatabricksControl
      databricks={ databricks }
    />
  );

  let errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();

  const error = databricks.waitFor('error');

  await act(async () => {
    databricks.fire('error', 'error');
    await error;
  });

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).not.toBeNull();
  expect(errorEl?.textContent).toBe('error');
});

test('Databricks control clears error on select input', async () => {
  const databricks = new Databricks();
  databricks.credentials = testInstances();
  const output = render(
    <DatabricksControl
      databricks={ databricks }
    />
  );

  let errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();

  const error = databricks.waitFor('error');

  await act(async () => {
    databricks.fire('error', 'error');
    await error;
  });

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).not.toBeNull();
  expect(errorEl?.textContent).toBe('error');

  const select = output.container.querySelector<HTMLSelectElement>('#rstudio_label_databricks_workspace');
  expect(select).not.toBeNull();
  userEvent.selectOptions(select!, databricks.credentials[0].url);

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();
});

test('Databricks control renders info about no workspaces', () => {
  const databricks = new Databricks();
  const output = render(
    <DatabricksControl
      databricks={ databricks }
    />
  );

  const decoEl = output.container.querySelector('.decoration:not(.error)');
  expect(decoEl).not.toBeNull();
  expect(decoEl).not.toBeEmptyDOMElement();
});

test('Databricks control updates active role', async () => {
  const databricks = new Databricks();
  databricks.credentials = testInstances();
  const output = render(
    <DatabricksControl
      databricks={ databricks }
    />
  );

  expect(databricks.activeCredential).not.toBeDefined();

  const setActive = databricks.waitFor('set-active-credential');
  const select = output.container.querySelector<HTMLSelectElement>('#rstudio_label_databricks_workspace');
  expect(select).not.toBeNull();
  userEvent.selectOptions(select!, databricks.credentials[0].url);

  await setActive;
  expect(databricks.activeCredential).toBe(databricks.credentials[0].url);
});

describe('Databricks control sign in button states', () => {
  test('displays "Sign In" if instance is not authed', () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();
    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Sign In');
    expect(signInBtn).not.toBeDisabled();
  });

  test('cancel sign in button hidden if instance is not authed', () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();
    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).toBeNull();
  });

  test('displays "Signing In..." (disabled) if instance is already pending', () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();

    const signIn = new Deferred<string>();
    databricks.pendingSignIns.set(databricks.credentials[0].url, signIn);

    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Signing In...');
    expect(signInBtn).toBeDisabled();
  });

  test('displays cancel sign in button if instance is already pending', () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();

    const signIn = new Deferred<string>();
    databricks.pendingSignIns.set(databricks.credentials[0].url, signIn);

    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).not.toBeNull();
  });

  test('responds to start-sign-in event, displays "Signing In..." (disabled)', async () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();
    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Sign In');
    expect(signInBtn).not.toBeDisabled();

    const signIn = new Deferred<string>();
    databricks.pendingSignIns.set(databricks.credentials[0].url, signIn);

    const started = databricks.waitFor('start-sign-in');
    await act(async () => {
      databricks.fire('start-sign-in', databricks.credentials[0]);
      await started;
    });

    expect(signInBtn).toHaveTextContent('Signing In...');
    expect(signInBtn).toBeDisabled();

  });

  test('responds to start-sign-in event, displays cancel sign in button', async () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();

    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    let cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).toBeNull();

    const signIn = new Deferred<string>();
    databricks.pendingSignIns.set(databricks.credentials[0].url, signIn);

    const started = databricks.waitFor('start-sign-in');
    await act(async () => {
      databricks.fire('start-sign-in', databricks.credentials[0]);
      await started;
    });

    cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).not.toBeNull();
  });

  describe('responds to end-sign-in-event', () => {

    test('instance not authed, displays "Sign In"', async () => {
      const databricks = new Databricks();
      databricks.credentials = testInstances();

      const signIn = new Deferred<string>();
      databricks.pendingSignIns.set(databricks.credentials[0].url, signIn);

      const output = render(
        <DatabricksControl
          databricks={ databricks }
        />
      );

      const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
      expect(signInBtn).not.toBeNull();

      expect(signInBtn).toHaveTextContent('Signing In...');
      expect(signInBtn).toBeDisabled();

      const ended = databricks.waitFor('end-sign-in');
      await act(async () => {
        databricks.pendingSignIns.delete(databricks.credentials[0].url);
        databricks.fire('end-sign-in', databricks.credentials[0]);
        await ended;
      });

      expect(signInBtn).toHaveTextContent('Sign In');
      expect(signInBtn).not.toBeDisabled();
    });

    test('authed, displays "Signed In"', async () => {
      const databricks = new Databricks();
      databricks.credentials = testInstances();

      const signIn = new Deferred<string>();
      databricks.pendingSignIns.set(databricks.credentials[0].url, signIn);

      const output = render(
        <DatabricksControl
          databricks={ databricks }
        />
      );

      const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
      expect(signInBtn).not.toBeNull();

      expect(signInBtn).toHaveTextContent('Signing In...');
      expect(signInBtn).toBeDisabled();

      const ended = databricks.waitFor('end-sign-in');
      const credentials = databricks.waitFor('credentials');
      await act(async () => {
        databricks.pendingSignIns.delete(databricks.credentials[0].url);
        databricks.credentials[0].authenticated = true;
        databricks.fire('end-sign-in', databricks.credentials[0], true);
        databricks.fire('credentials', databricks.credentials);
        await ended;
        await credentials;
      });

      expect(signInBtn).toHaveTextContent('Signed In');
      expect(signInBtn).toBeDisabled();
    });

    test('hides cancel sign in option', async () => {
      const databricks = new Databricks();
      databricks.credentials = testInstances();

      const signIn = new Deferred<string>();
      databricks.pendingSignIns.set(databricks.credentials[0].url, signIn);

      const output = render(
        <DatabricksControl
          databricks={ databricks }
        />
      );

      let cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
      expect(cancelSignInBtn).not.toBeNull();
    
      const ended = databricks.waitFor('end-sign-in');
      await act(async () => {
        databricks.pendingSignIns.delete(databricks.credentials[0].url);
        databricks.fire('end-sign-in', databricks.credentials[0]);
        await ended;
      });

      cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');

      expect(cancelSignInBtn).toBeNull();
    });
  });

  test('displays "Signed in" (disabled) if instance is already authed', () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();
    databricks.credentials[0].authenticated = true;

    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Signed In');
    expect(signInBtn).toBeDisabled();
  });

  test('cancel sign in button hidden if instance is already authed', () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();
    databricks.credentials[0].authenticated = true;

    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).toBeNull();
  });

  test('displays "Retry" if there is an error', async () => {
    const databricks = new Databricks();
    databricks.credentials = testInstances();

    const output = render(
      <DatabricksControl
        databricks={ databricks }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    const error = databricks.waitFor('error');
    await act(async () => {
      databricks.fire('error', 'error');
      await error;
    });

    expect(signInBtn).toHaveTextContent('Retry');
    expect(signInBtn).not.toBeDisabled();
  });

});
