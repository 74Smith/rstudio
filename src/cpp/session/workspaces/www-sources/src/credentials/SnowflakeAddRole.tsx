import React from 'react';
import { Snowflake, toValidIdentifier } from './Snowflake';
import { useState } from 'react';

import './Credentials.css';

export interface SnowflakeAddRoleProps {
  accountId: string
  displayName?: string
  snowflake: Snowflake
}

export function SnowflakeAddRole({ 
  accountId,
  displayName=accountId,
  snowflake
}: SnowflakeAddRoleProps) {

  const [ role, setRole ] = useState('');

  const onAddRoleNameInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    const roleName = evt.currentTarget.value;
    setRole(roleName);
  };

  const onAddRole = () => {
    if (accountId === '') { return; }
    const roleName = toValidIdentifier(role);
    setRole('');

    // the reason why this logic is here and not in Snowflake.ts is because
    // addRole should only be responsible for preventing duplicate roles
    // and not for handling this specific UX case
    const uid = snowflake.getSnowflakeCredUid(accountId, roleName);
    if (uid) {
      snowflake.setActiveCredential(uid); 
      snowflake.signIn(uid);
      return;
    }

    snowflake.addRole(accountId, roleName);
  };

  return (
    <div 
      className={ 'oauth-control' } 
      style={ { gridTemplateColumns: ' 2.5rem 1fr 1fr max-content' } }
    >
      <input
        title='Role Name (Optional)'
        placeholder="Role Name (Optional)"
        value={ role }
        onInput={ onAddRoleNameInput }
        style={ { flex: '1' } }
      />
      <button
        data-action="submit-add-role"
        className="btn auth-action btn-default"
        onClick={ onAddRole }
        title={ `Add Role to ${displayName}` }
        aria-label={ `Add Role to ${displayName}` }
      >
        <i className="bi bi-plus"/>
        <span>
          Add Role
        </span>
      </button>
    </div>
  );
}
