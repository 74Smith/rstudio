/*
import React from 'react';
import '@testing-library/jest-dom';
import { SnowflakeAddRole } from './SnowflakeAddRole';
import { Snowflake, testAccountsMap, testRoles } from './Snowflake';
import { render } from '@testing-library/react';
import userEvent from '@testing-library/user-event';

test('Snowflake add role smoke test', () => {
  const snowflake = new Snowflake(testAccountsMap());
  snowflake.credentials = testRoles();
  render(<SnowflakeAddRole
    accountOptions={ snowflake.getAccountOptions() }
    snowflake={ snowflake }
    onRoleAdded={ jest.fn() }
    onCanceled={ jest.fn() }
  />);
});

test('Snowflake add role selects an account by default', () => {
  const snowflake = new Snowflake(testAccountsMap());
  snowflake.credentials = testRoles();
  const options = snowflake.getAccountOptions();
  const output = render(<SnowflakeAddRole
    accountOptions={ options }
    snowflake={ snowflake }
    onRoleAdded={ jest.fn() }
    onCanceled={ jest.fn() }
  />);

  expect(options.length).toBe(2);

  const select = output.container.querySelector<HTMLSelectElement>('#rstudio_label_snowflake_account');
  expect(select).not.toBeNull();

  expect(select?.value).toBe(options[0].id);
  expect(select?.value).not.toBe(options[1].id);
});

test('Snowflake add role shows pending if snowflake is adding (any) role', () => {
  const snowflake = new Snowflake(testAccountsMap());
  snowflake.credentials = [ ...testRoles(), {
    account_id: 'posit-software-pbc',
    name: '',
    authenticated: false,
    oauth_client: null,
    uid: 'snowflake-role-99',
    registered: false
  } ];
  snowflake.pendingAddRoles.add('snowflake-role-99');
  const options = snowflake.getAccountOptions();
  const output = render(<SnowflakeAddRole
    accountOptions={ options }
    snowflake={ snowflake }
    onRoleAdded={ jest.fn() }
    onCanceled={ jest.fn() }
  />);

  const addRoleButton = output.container.querySelector<HTMLButtonElement>('button[data-action="submit-add-role"]');
  expect(addRoleButton).not.toBeNull();
  expect(addRoleButton?.disabled).toBe(true);
  expect(addRoleButton).toHaveTextContent('Signing In...');

  const cancelAddRoleButton = output.container.querySelector<HTMLButtonElement>('button[data-action="cancel-add-role"]');
  expect(cancelAddRoleButton).not.toBeNull();
});

describe('Snowflake add role, submission logic', () => {
  test('empty role (duplicate of default)', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.setActiveCredential = jest.fn();
    snowflake.signIn = jest.fn();
    snowflake.addRole = jest.fn();
    const onCanceled = jest.fn();
    const options = snowflake.getAccountOptions();
    const output = render(<SnowflakeAddRole
      accountOptions={ options }
      snowflake={ snowflake }
      onRoleAdded={ jest.fn() }
      onCanceled={ onCanceled }
    />);

    const addRoleButton = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(addRoleButton).not.toBeNull();

    userEvent.click(addRoleButton!);

    expect(snowflake.setActiveCredential).toHaveBeenCalledWith('snowflake-role-2'); 
    expect(snowflake.signIn).toHaveBeenCalled(); 
    expect(onCanceled).toHaveBeenCalled();

    expect(snowflake.addRole).not.toHaveBeenCalled();
  });

  test('non-empty duplicate role', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.setActiveCredential = jest.fn();
    snowflake.signIn = jest.fn();
    snowflake.addRole = jest.fn();
    const onCanceled = jest.fn();
    const options = snowflake.getAccountOptions();
    const output = render(<SnowflakeAddRole
      accountOptions={ options }
      snowflake={ snowflake }
      onRoleAdded={ jest.fn() }
      onCanceled={ onCanceled }
    />);

    const addRoleButton = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(addRoleButton).not.toBeNull();

    const roleInput = output.container.querySelector<HTMLInputElement>('input[title*="Role Name"]');
    expect(roleInput).not.toBeNull();
    userEvent.type(roleInput!, 'DEVELOPER');

    userEvent.click(addRoleButton!);

    expect(snowflake.setActiveCredential).toHaveBeenCalledWith('snowflake-role-3'); 
    expect(snowflake.signIn).toHaveBeenCalled(); 
    expect(onCanceled).toHaveBeenCalled();

    expect(snowflake.addRole).not.toHaveBeenCalled();
  });

  test('non-empty non-duplicate role', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.setActiveCredential = jest.fn();
    snowflake.signIn = jest.fn();
    snowflake.addRole = jest.fn();
    const onCanceled = jest.fn();
    const options = snowflake.getAccountOptions();
    const output = render(<SnowflakeAddRole
      accountOptions={ options }
      snowflake={ snowflake }
      onRoleAdded={ jest.fn() }
      onCanceled={ onCanceled }
    />);

    const addRoleButton = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(addRoleButton).not.toBeNull();

    const roleInput = output.container.querySelector<HTMLInputElement>('input[title*="Role Name"]');
    expect(roleInput).not.toBeNull();
    userEvent.type(roleInput!, 'NEW ROLE');

    userEvent.click(addRoleButton!);

    expect(snowflake.setActiveCredential).not.toHaveBeenCalled(); 
    expect(snowflake.signIn).not.toHaveBeenCalled(); 
    expect(onCanceled).not.toHaveBeenCalled();

    expect(snowflake.addRole).toHaveBeenCalledWith('posit-software-pbc', 'NEW ROLE');
  });
});
*/
