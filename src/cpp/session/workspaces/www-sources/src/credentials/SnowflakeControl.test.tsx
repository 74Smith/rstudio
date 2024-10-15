import React from 'react';
import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { Snowflake, testAccountsMap, testRoles } from './Snowflake';
import { SnowflakeControl } from './SnowflakeControl';
import { Deferred } from '../client/Deferred';
import userEvent from '@testing-library/user-event';

test('Snowflake control smoke test', () => {
  const snowflake = new Snowflake(testAccountsMap());
  render(<SnowflakeControl snowflake={ snowflake }/>);
});

test('Snowflake control renders roles, client contains roles', () => {
  const snowflake = new Snowflake(testAccountsMap());
  snowflake.credentials = testRoles();
  const output = render(
    <SnowflakeControl
      snowflake={ snowflake }
    />
  );

  const select = output.container.querySelector('#rstudio_label_snowflake_role');
  expect(select).not.toBeNull();

  const options = select?.querySelectorAll('option');
  expect(options).toHaveLength(5);
  expect(options?.item(0)).toHaveTextContent('Default Role');
  expect(options?.item(1)).toHaveTextContent('DEVELOPER');
  expect(options?.item(2)).toHaveTextContent('Default Role');
  expect(options?.item(3)).toHaveTextContent('"APP GROUP - SNOWFLAKE-DEV - DEVELOPER"');
  expect(options?.item(4)).toHaveTextContent('DEVELOPER');

  const groups = select?.querySelectorAll('optgroup');
  expect(groups).toHaveLength(2);
  expect(groups?.item(0)).toHaveAttribute('label', 'Posit Software Pbc');
  expect(groups?.item(1)).toHaveAttribute('label', 'Posit Software Pbc Dev');
});

test('Snowflake control renders roles, no initial roles, client updates roles after mount', async () => {
  const snowflake = new Snowflake(testAccountsMap());
  const output = render(
    <SnowflakeControl
      snowflake={ snowflake }
    />
  );

  const select = output.container.querySelector('#rstudio_label_snowflake_role');
  expect(select).not.toBeNull();

  let options = select?.querySelectorAll('option');
  expect(options).toHaveLength(0);

  snowflake.credentials = testRoles();
  const credentials = snowflake.waitFor('credentials');

  await act(async () => {
    snowflake.fire('credentials', snowflake.credentials);
    await credentials;
  });

  expect(select).not.toBeNull();

  options = select?.querySelectorAll('option');
  expect(options).toHaveLength(5);
  expect(options?.item(0)).toHaveTextContent('Default Role');
  expect(options?.item(1)).toHaveTextContent('DEVELOPER');
  expect(options?.item(2)).toHaveTextContent('Default Role');
  expect(options?.item(3)).toHaveTextContent('"APP GROUP - SNOWFLAKE-DEV - DEVELOPER"');
  expect(options?.item(4)).toHaveTextContent('DEVELOPER');
});

test('Snowflake control responds to changing roles', async () => {
  const snowflake = new Snowflake(testAccountsMap());
  snowflake.credentials = testRoles();
  const output = render(
    <SnowflakeControl
      snowflake={ snowflake }
    />
  );

  const select = output.container.querySelector('#rstudio_label_snowflake_role');
  expect(select).not.toBeNull();

  let options = select?.querySelectorAll('option');
  expect(options).toHaveLength(5);
  expect(options?.item(0)).toHaveTextContent('Default Role');
  expect(options?.item(1)).toHaveTextContent('DEVELOPER');
  expect(options?.item(2)).toHaveTextContent('Default Role');
  expect(options?.item(3)).toHaveTextContent('"APP GROUP - SNOWFLAKE-DEV - DEVELOPER"');
  expect(options?.item(4)).toHaveTextContent('DEVELOPER');

  snowflake.credentials = [ ...snowflake.credentials, { 
    account_id: 'posit-software-pbc-dev',
    name: 'NEW_ROLE',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-99',
    registered: false
  } ];
  const credentials = snowflake.waitFor('credentials');

  await act(async () => {
    snowflake.fire('credentials', snowflake.credentials);
    await credentials;
  });

  expect(select).not.toBeNull();

  options = select?.querySelectorAll('option');
  expect(options).toHaveLength(6);
  expect(options?.item(5)).toHaveTextContent('NEW_ROLE');
});

test('Snowflake control renders an error', async () => {
  const snowflake = new Snowflake(testAccountsMap());
  const output = render(
    <SnowflakeControl
      snowflake={ snowflake }
    />
  );

  let errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();

  const error = snowflake.waitFor('error');

  await act(async () => {
    snowflake.fire('error', 'error');
    await error;
  });

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).not.toBeNull();
  expect(errorEl?.textContent).toBe('error');
});

test('Snowflake control clears error on select input', async () => {
  const snowflake = new Snowflake(testAccountsMap());
  snowflake.credentials = testRoles();
  const output = render(
    <SnowflakeControl
      snowflake={ snowflake }
    />
  );

  let errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();

  const error = snowflake.waitFor('error');

  await act(async () => {
    snowflake.fire('error', 'error');
    await error;
  });

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).not.toBeNull();
  expect(errorEl?.textContent).toBe('error');

  const select = output.container.querySelector<HTMLSelectElement>('#rstudio_label_snowflake_role');
  expect(select).not.toBeNull();
  userEvent.selectOptions(select!, snowflake.credentials[0].uid);

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();
});

test('Snowflake control renders info about no roles', () => {
  const snowflake = new Snowflake();
  const output = render(
    <SnowflakeControl
      snowflake={ snowflake }
    />
  );

  const decoEl = output.container.querySelector('.decoration:not(.error)');
  expect(decoEl).not.toBeNull();
  expect(decoEl).not.toBeEmptyDOMElement();
});

test('Snowflake control updates active role', async () => {
  const snowflake = new Snowflake(testAccountsMap());
  snowflake.credentials = testRoles();
  const output = render(
    <SnowflakeControl
      snowflake={ snowflake }
    />
  );

  expect(snowflake.activeCredential).not.toBeDefined();

  const setActive = snowflake.waitFor('set-active-credential');
  const select = output.container.querySelector<HTMLSelectElement>('#rstudio_label_snowflake_role');
  expect(select).not.toBeNull();
  userEvent.selectOptions(select!, snowflake.credentials[0].uid);

  await setActive;
  expect(snowflake.activeCredential).toBe(snowflake.credentials[0].uid);
});

describe('Snowflake control sign in button states', () => {
  test('displays "Sign In" if role is not authed', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Sign In');
    expect(signInBtn).not.toBeDisabled();
  });

  test('cancel sign in button hidden if role is not authed', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).toBeNull();
  });

  test('displays "Signing In..." (disabled) if role is already pending', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();

    const signIn = new Deferred<string>();
    snowflake.pendingSignIns.set(snowflake.credentials[0].uid, signIn);

    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Signing In...');
    expect(signInBtn).toBeDisabled();
  });

  test('displays cancel sign in button if role is already pending', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();

    const signIn = new Deferred<string>();
    snowflake.pendingSignIns.set(snowflake.credentials[0].uid, signIn);

    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).not.toBeNull();
  });

  test('responds to start-sign-in event, displays "Signing In..." (disabled)', async () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Sign In');
    expect(signInBtn).not.toBeDisabled();

    const signIn = new Deferred<string>();
    snowflake.pendingSignIns.set(snowflake.credentials[0].uid, signIn);

    const started = snowflake.waitFor('start-sign-in');
    await act(async () => {
      snowflake.fire('start-sign-in', snowflake.credentials[0]);
      await started;
    });

    expect(signInBtn).toHaveTextContent('Signing In...');
    expect(signInBtn).toBeDisabled();

  });

  test('responds to start-sign-in event, displays cancel sign in button', async () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();

    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    let cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).toBeNull();

    const signIn = new Deferred<string>();
    snowflake.pendingSignIns.set(snowflake.credentials[0].uid, signIn);

    const started = snowflake.waitFor('start-sign-in');
    await act(async () => {
      snowflake.fire('start-sign-in', snowflake.credentials[0]);
      await started;
    });

    cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).not.toBeNull();
  });

  describe('responds to end-sign-in-event', () => {

    test('role not authed, displays "Sign In"', async () => {
      const snowflake = new Snowflake(testAccountsMap());
      snowflake.credentials = testRoles();

      const signIn = new Deferred<string>();
      snowflake.pendingSignIns.set(snowflake.credentials[0].uid, signIn);

      const output = render(
        <SnowflakeControl
          snowflake={ snowflake }
        />
      );

      const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
      expect(signInBtn).not.toBeNull();

      expect(signInBtn).toHaveTextContent('Signing In...');
      expect(signInBtn).toBeDisabled();

      const ended = snowflake.waitFor('end-sign-in');
      await act(async () => {
        snowflake.pendingSignIns.delete(snowflake.credentials[0].uid);
        snowflake.fire('end-sign-in', snowflake.credentials[0]);
        await ended;
      });

      expect(signInBtn).toHaveTextContent('Sign In');
      expect(signInBtn).not.toBeDisabled();
    });

    test('authed, displays "Signed In"', async () => {
      const snowflake = new Snowflake(testAccountsMap());
      snowflake.credentials = testRoles();

      const signIn = new Deferred<string>();
      snowflake.pendingSignIns.set(snowflake.credentials[0].uid, signIn);

      const output = render(
        <SnowflakeControl
          snowflake={ snowflake }
        />
      );

      const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
      expect(signInBtn).not.toBeNull();

      expect(signInBtn).toHaveTextContent('Signing In...');
      expect(signInBtn).toBeDisabled();

      const ended = snowflake.waitFor('end-sign-in');
      const credentials = snowflake.waitFor('credentials');
      await act(async () => {
        snowflake.pendingSignIns.delete(snowflake.credentials[0].uid);
        snowflake.credentials[0].authenticated = true;
        snowflake.fire('end-sign-in', snowflake.credentials[0], true);
        snowflake.fire('credentials', snowflake.credentials);
        await ended;
        await credentials;
      });

      expect(signInBtn).toHaveTextContent('Signed In');
      expect(signInBtn).toBeDisabled();
    });

    test('hides cancel sign in option', async () => {
      const snowflake = new Snowflake(testAccountsMap());
      snowflake.credentials = testRoles();

      const signIn = new Deferred<string>();
      snowflake.pendingSignIns.set(snowflake.credentials[0].uid, signIn);

      const output = render(
        <SnowflakeControl
          snowflake={ snowflake }
        />
      );

      let cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
      expect(cancelSignInBtn).not.toBeNull();
    
      const ended = snowflake.waitFor('end-sign-in');
      await act(async () => {
        snowflake.pendingSignIns.delete(snowflake.credentials[0].uid);
        snowflake.fire('end-sign-in', snowflake.credentials[0]);
        await ended;
      });

      cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');

      expect(cancelSignInBtn).toBeNull();
    });
  });

  test('displays "Signed in" (disabled) if role is already authed', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.credentials[0].authenticated = true;

    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    expect(signInBtn).toHaveTextContent('Signed In');
    expect(signInBtn).toBeDisabled();
  });

  test('cancel sign in button hidden if role is already authed', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.credentials[0].authenticated = true;

    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const cancelSignInBtn = output.container.querySelector('button[data-action="cancel-sign-in"]');
    expect(cancelSignInBtn).toBeNull();
  });

  test('displays "Retry" if there is an error', async () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();

    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const signInBtn = output.container.querySelector('button[data-action="sign-in"]');
    expect(signInBtn).not.toBeNull();

    const error = snowflake.waitFor('error');
    await act(async () => {
      snowflake.fire('error', 'error');
      await error;
    });

    expect(signInBtn).toHaveTextContent('Retry');
    expect(signInBtn).not.toBeDisabled();
  });
});

describe('Snowflake control switches to add role mode', () => {
  test('user clicks "Add Role"', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const addRoleBtn = output.container.querySelector('button[data-action="add-role"]');
    expect(addRoleBtn).not.toBeNull();

    userEvent.click(addRoleBtn!);

    const cancelAddRoleBtn = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(cancelAddRoleBtn).not.toBeNull();

    const backBtn = output.container.querySelector('button[data-action="back"]');
    expect(backBtn).not.toBeNull();
  });

  test('automatically switches mode on mount if add role is already pending', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.pendingAddRoles.add(snowflake.credentials[0].uid);

    const output = render(
      <SnowflakeControl
        snowflake={ snowflake }
      />
    );

    const addRoleBtn = output.container.querySelector('button[data-action="add-role"]');
    expect(addRoleBtn).toBeNull();

    const cancelAddRoleBtn = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(cancelAddRoleBtn).not.toBeNull();

    const backBtn = output.container.querySelector('button[data-action="back"]');
    expect(backBtn).not.toBeNull();
  });
});
