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
    accountId='posit-software-pbc'
    snowflake={ snowflake }
  />);
});

describe('Snowflake add role, submission logic', () => {
  test('empty role (duplicate of default)', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.setActiveCredential = jest.fn();
    snowflake.signIn = jest.fn();
    snowflake.addRole = jest.fn();
    const output = render(<SnowflakeAddRole
      accountId={ 'posit-software-pbc' }
      snowflake={ snowflake }
    />);

    const addRoleButton = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(addRoleButton).not.toBeNull();

    userEvent.click(addRoleButton!);

    expect(snowflake.setActiveCredential).toHaveBeenCalledWith('snowflake-role-3');

    expect(snowflake.addRole).not.toHaveBeenCalled();
  });

  test('non-empty duplicate role', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.setActiveCredential = jest.fn();
    snowflake.signIn = jest.fn();
    snowflake.addRole = jest.fn();
    const output = render(<SnowflakeAddRole
      accountId={ 'posit-software-pbc' }
      snowflake={ snowflake }
    />);

    const addRoleButton = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(addRoleButton).not.toBeNull();

    const roleInput = output.container.querySelector<HTMLInputElement>('input[title*="Role Name"]');
    expect(roleInput).not.toBeNull();
    userEvent.type(roleInput!, 'DEVELOPER');

    userEvent.click(addRoleButton!);

    expect(snowflake.setActiveCredential).toHaveBeenCalledWith('snowflake-role-4');

    expect(snowflake.addRole).not.toHaveBeenCalled();
  });

  test('non-empty non-duplicate role', () => {
    const snowflake = new Snowflake(testAccountsMap());
    snowflake.credentials = testRoles();
    snowflake.setActiveCredential = jest.fn();
    snowflake.signIn = jest.fn();
    snowflake.addRole = jest.fn();
    const output = render(<SnowflakeAddRole
      accountId={ 'posit-software-pbc' }
      snowflake={ snowflake }
    />);

    const addRoleButton = output.container.querySelector('button[data-action="submit-add-role"]');
    expect(addRoleButton).not.toBeNull();

    const roleInput = output.container.querySelector<HTMLInputElement>('input[title*="Role Name"]');
    expect(roleInput).not.toBeNull();
    userEvent.type(roleInput!, 'NEW ROLE');

    userEvent.click(addRoleButton!);

    expect(snowflake.setActiveCredential).not.toHaveBeenCalled(); 
    expect(snowflake.signIn).not.toHaveBeenCalled(); 

    expect(snowflake.addRole).toHaveBeenCalledWith('posit-software-pbc', '"NEW ROLE"');
  });
});
