import React, { useEffect } from 'react';
import { Snowflake, toValidIdentifier } from './Snowflake';
import{ SnowflakeLogo } from './SnowflakeControl';
import { SnowflakeRole, SnowflakeAccountOptions } from 'launcher/LauncherModel';
import { useState } from 'react';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';

import './Credentials.css';

export interface SnowflakeAddRoleProps {
  accountOptions: SnowflakeAccountOptions[];
  snowflake: Snowflake;
  onRoleAdded: (role: SnowflakeRole) => void;
  onCanceled: () => void;
}

export function SnowflakeAddRole({ 
  accountOptions,
  snowflake,
  onRoleAdded,
  onCanceled 
}: SnowflakeAddRoleProps) {
  const id = 'rstudio_label_snowflake_account';

  const [ accountId, setAccountId ] = useState(accountOptions[0]?.id || '');
  const [ role, setRole ] = useState('');
  const [ error, setError ] = useState('');
  const [ pending, setPending ] = useState(false);

  const onAccountSelectInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const accountId = evt.currentTarget.value;
    setAccountId(accountId);
  };

  const onAddRoleNameInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    setError('');
    const roleName = evt.currentTarget.value;
    setRole(roleName);
  };

  const onAddRole = () => {
    if (accountId === '') { return; }
    setError('');

    // Ensure role name is a valid Snowflake identifier
    let roleName: string = toValidIdentifier(role);
    setRole(roleName);

    // the reason why this logic is here and not in Snowflake.ts is because
    // addRole should only be responsible for preventing duplicate roles
    // and not for handling this specific UX case
    const uid = snowflake.getSnowflakeCredUid(accountId, roleName);
    if (uid) {
      snowflake.setActiveCredential(uid); 
      snowflake.signIn(uid);
      onCanceled();
      return;
    }

    setPending(true);
    snowflake.addRole(accountId, roleName);
  };

  const onCancel = () => {
    setError('');
    const uid = snowflake.getSnowflakeCredUid(accountId, role);
    if (!uid) { return; }
    snowflake.cancelSignIn(uid);
  };

  useEffect(() => {
    const onError = (err: string) => {
      setError(err);
      setPending(false);
    };

    const onCredentialAdded = (role: SnowflakeRole) => {
      setPending(false);
      onRoleAdded(role);
    };

    const onEndSignIn = () => {
      setPending(false);
    };

    const [ , pendingAddRole ] = snowflake.getCredential(Array.from(snowflake.pendingAddRoles)[0] || '');
    if (pendingAddRole) {
      setRole(pendingAddRole.name);
      setAccountId(pendingAddRole.account_id);
      setPending(true);
    }

    snowflake.on('error', onError);
    snowflake.on('add-credential', onCredentialAdded);
    snowflake.on('end-sign-in', onEndSignIn);

    return () => {
      snowflake.off('error', onError);
      snowflake.off('add-credential', onCredentialAdded);
      snowflake.off('end-sign-in', onEndSignIn);
    };

  }, [ snowflake, onRoleAdded ]);

  return (
    <div 
      className={ `resource-limit credential-control ${!accountOptions.length ? 'disabled': ''}` } 
      style={ { gridTemplateColumns: ' 2.5rem 1fr 1fr max-content' } }
      id="rstudio_group_snowflake_account"
      { ...!accountOptions.length && { inert: 'true' } }
    >
      <label htmlFor={ id }>Snowflake Account</label>
      <SnowflakeLogo />
      <Select
        id={ id }
        value={ accountId }
        onInput={ onAccountSelectInput }
        disabled={ pending }
      >
        { accountOptions.map(account =>
          <option key={ account.id } value={ account.id }>
            { account.display_name || prettifyName(account.id) }
          </option>
        ) }
      </Select>
      <input
        title='Role Name (Optional)'
        placeholder="Role Name (Optional)"
        value={ role }
        onInput={ onAddRoleNameInput }
        disabled={ pending }
      />
      <div className="credential-actions">
        <button
          data-action="back"
          className='btn btn-secondary'
          onClick={ onCanceled }
        >
          Back
        </button>
        <button
          data-action="submit-add-role"
          className={ `btn ${pending ? 'btn-secondary' : 'btn-primary'}` }
          onClick={ onAddRole }
          disabled={ pending }
        >
          { pending ? 'Signing In...' : 'Add Role' }
        </button>
        <Show when={ pending }>
          <button 
            data-action="cancel-add-role"
            title="Cancel add role" 
            style={ {
              color: 'var(--red)',
              borderColor: 'var(--red)',
              minWidth: 0
            } }
            className="btn btn-secondary" 
            onClick={ onCancel }
          >
            &#10005;
          </button>
        </Show>
      </div>
      <Show when={ error }>
        <div className="decoration error">
          { error }
        </div>
      </Show>
    </div>
  );
}
