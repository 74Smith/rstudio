import React, { useEffect } from 'react';
import { Snowflake } from './Snowflake';
import { SnowflakeRole } from 'launcher/LauncherModel';
import { useState } from 'react';
import { Show } from '../comps/Show';

import './Credentials.css';

export interface SnowflakeAddRoleProps {
  accountId: string
  snowflake: Snowflake;
  onRoleAdded: (role: SnowflakeRole) => void;
  onCanceled: () => void;
}

export function SnowflakeAddRole({ 
  accountId,
  snowflake,
  onRoleAdded,
  onCanceled 
}: SnowflakeAddRoleProps) {
  const [ role, setRole ] = useState('');
  const [ pending, setPending ] = useState(false);

  const onAddRoleNameInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    const roleName = evt.currentTarget.value;
    setRole(roleName);
  };

  const onAddRole = () => {
    if (accountId === '') { return; }

    // the reason why this logic is here and not in Snowflake.ts is because
    // addRole should only be responsible for preventing duplicate roles
    // and not for handling this specific UX case
    const uid = snowflake.getSnowflakeCredUid(accountId, role);
    if (uid) {
      snowflake.setActiveCredential(uid); 
      snowflake.signIn(uid);
      onCanceled();
      return;
    }

    setPending(true);
    snowflake.addRole(accountId, role);
  };

  const onCancel = () => {
    const uid = snowflake.getSnowflakeCredUid(accountId, role);
    if (!uid) { return; }
    snowflake.cancelSignIn(uid);
  };

  useEffect(() => {
    const onError = (err: string) => {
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
      className={ 'oauth-control' } 
      style={ { gridTemplateColumns: ' 2.5rem 1fr 1fr max-content' } }
    >
      <input
        title='Role Name (Optional)'
        placeholder="Role Name (Optional)"
        value={ role }
        onInput={ onAddRoleNameInput }
        disabled={ pending }
      />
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
            minWidth: 36
          } }
          className="btn btn-secondary" 
          onClick={ onCancel }
        >
            &#10005;
        </button>
      </Show>
    </div>
  );
}
