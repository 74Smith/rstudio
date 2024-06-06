import React, { useEffect } from 'react';
import { Snowflake } from './Snowflake';
import{ SnowflakeLogo } from './SnowflakeControl';
import { SnowflakeRole, SnowflakeAccountOptions } from 'launcher/LauncherModel';
import { useState } from 'react';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';

import './Credentials.css';

export interface SnowflakeAddRoleProps {
  accountOptions: SnowflakeAccountOptions[];
  snowflake: Snowflake;
  onRoleAdded: (role: SnowflakeRole) => void;
  onCanceled: () => void;
}

export function SnowflakeAddRole( { accountOptions, snowflake: propSnowflake, onRoleAdded, onCanceled }: SnowflakeAddRoleProps ) {
  const id = 'rstudio_label_snowflake_account';

  const [ snowflake ] = useState(new Snowflake(propSnowflake.accounts));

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
    setPending(true);
    snowflake.addRole(accountId, role);
  };

  useEffect(() => {
    const onError = (err: string) => {
      setError(err);
      setPending(false);
      snowflake.credentials = [];
    };

    const onCredentialAdded = (role: SnowflakeRole) => {
      setPending(false);
      onRoleAdded(role);
    };

    snowflake.on('error', onError);
    snowflake.on('add-credential', onCredentialAdded);

    return () => {
      snowflake.off('error', onError);
      snowflake.off('add-credential', onCredentialAdded);
    };

  }, [ snowflake, onRoleAdded ]);

  return (
    <div 
      className={ `resource-limit credential-control ${!accountOptions.length ? 'disabled': ''}` } 
      id="rstudio_group_snowflake_account"
      { ...!accountOptions.length && { inert: 'true' } }
    >
      <label htmlFor={ id }>Snowflake Account</label>
      <SnowflakeLogo />
      <div className="flex center" style={ { gap: '4px' } }>
        <select
          id={ id }
          style={ { flex: 1 } }
          value={ accountId }
          onInput={ onAccountSelectInput }
          disabled={ pending }
        >
          { accountOptions.map(account =>
            <option key={ account.id } value={ account.id }>
              { account.display_name || prettifyName(account.id) }
            </option>
          ) }
        </select>
        <input
          title='Role Name (Optional)'
          placeholder="Role Name (Optional)"
          style={ { flex: 1 } }
          value={ role }
          onInput={ onAddRoleNameInput }
          disabled={ pending }
        />
        <button
          className='btn btn-secondary'
          onClick={ onCanceled }
          disabled={ pending }
        >
          Cancel
        </button>
        <button
          className='btn btn-primary'
          onClick={ onAddRole }
          disabled={ pending }
        >
          { pending ? 'Signing in...' : 'Add Role' }
        </button>
      </div>
      <Show when={ error }>
        <div className="decoration error">
          { error }
        </div>
      </Show>
    </div>
  );
}