import React, { useMemo } from 'react';
import { Snowflake } from './Snowflake';
import { SnowflakeRole, SnowflakeAccountOptions } from 'launcher/LauncherModel';
import { SnowflakeAddRole } from './SnowflakeAddRole';
import { useEffect, useState } from 'react';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';
import { isAuthenticated } from './Credential';
import { Errors } from '../comps/Errors';

import './Credentials.css';
import './SnowflakeControl.css';
import logoUrl from '../images/snowflake_logo.svg';

export interface SnowflakeControlProps {
  snowflake: Snowflake
  select?: boolean
  canUse?: boolean
}

export function SnowflakeControl({ 
  snowflake,
  ...props
}: SnowflakeControlProps) {

  const id = 'rstudio_label_snowflake_role';

  const [ roles, setRoles ] = useState(
    snowflake.credentials.filter(role => props.canUse ? snowflake.canUse(role.uid) : true)
  );
  const [ roleSelectValue, setRoleSelectValue ] = useState(snowflake.activeCredential ?? (snowflake.getDefaultCredential() || ''));

  const [ pending, setPending ] = useState(snowflake.pending(roleSelectValue));
  const [ error, setError ] = useState('');
  const [ addRoleMode, setAddRoleMode ] = useState(snowflake.pendingAddRoles.size > 0);

  const authenticated = useMemo(() => {
    const role = roles.find(role => role.uid === roleSelectValue);
    return isAuthenticated(role);
  }, [ roles, roleSelectValue ]);

  const isCurrentRoleDefault = useMemo(() => {
    const role = roles.find(role => role.uid === roleSelectValue);
    return role?.name === '';
  }, [ roles, roleSelectValue ]);

  const signInDisabled = useMemo(() => {
    return !(roleSelectValue && !pending && !authenticated);
  }, [ roleSelectValue, pending, authenticated ]);

  const signInText = useMemo(() => {
    if (authenticated) {
      return 'Signed In';
    } else if (error) {
      return 'Retry';
    } else if (pending) {
      return 'Signing In...';
    } else {
      return 'Sign In';
    }
  }, [ authenticated, error, pending ]);

  const options = useMemo(() => {
    const accounts: SnowflakeAccountOptions[] = [];
    for (const role of roles) {
      const account = accounts.find(account => account.id === role.account_id);
      if (!account) {
        accounts.push({ id: role.account_id, display_name: role.account_display_name, roles: [ role ] });
      } else {
        account.roles.push(role);
      }
    }
    // sort by account name
    accounts.sort((a, b) => a.id.localeCompare(b.id));
    // sort by role name
    for (const account of accounts) {
      account.roles.sort((a, b) => a.name.localeCompare(b.name));
    }
    return accounts;
  }, [ roles ]);

  useEffect(() => {
    const onSignInEvent = () => {
      setPending(snowflake.pending(roleSelectValue));
    };

    const onSetActive = (id?: string) => {
      setRoleSelectValue(id || '');
      setPending(snowflake.pending(id));
    };

    setPending(snowflake.pending(roleSelectValue));

    snowflake.on('set-active-credential', onSetActive);
    snowflake.on('start-sign-in', onSignInEvent);
    snowflake.on('end-sign-in', onSignInEvent);

    return () => {
      snowflake.off('set-active-credential', onSetActive);
      snowflake.off('start-sign-in', onSignInEvent);
      snowflake.off('end-sign-in', onSignInEvent);
    };
  }, [ snowflake, roleSelectValue ]);

  useEffect(() => {
    const onError = (error: string) => {
      setError(error);
    };

    const onCredentials = (roles: SnowflakeRole[]) => {
      setRoles(roles.filter(role => props.canUse ? snowflake.canUse(role.uid) : true));
    };

    snowflake.on('credentials', onCredentials);
    snowflake.on('error', onError);

    return () => {
      snowflake.off('credentials', onCredentials);
      snowflake.off('error', onError);
    };
  }, [ snowflake, props.canUse ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const id = evt.currentTarget.value;
    snowflake.setActiveCredential(id);
  };

  const onSignIn = () => {
    if (pending || authenticated) { return; }

    setError('');
    setPending(true);
    if (!roleSelectValue) { return; }
    snowflake.signIn(roleSelectValue);
  };

  const onCancel = () => {
    setError('');
    snowflake.cancelSignIn(roleSelectValue);
  };

  const onRefreshRoles = () => {
    setError('');
    snowflake.refreshRoles();
  };

  const select = (
    <Select
      id={ id }
      value={ roleSelectValue }
      onInput={ onInput }
      style={ { flex: 1 } }
      className={ isCurrentRoleDefault ? 'default-option' : '' }
    >
      { options.map(account =>
        <optgroup key={ account.id } label={ account.display_name || prettifyName(account.id) }>
          { account.roles.length && account.roles.map(role => 
            <option 
              key={ role.uid } 
              value={ role.uid } 
              disabled={ snowflake.pendingAddRoles.has(role.uid) }
            >
              { role.name || 'Default Role' }
            </option>
          ) }
        </optgroup>
      ) }
    </Select> 
  );

  if (props.select) { return select; }

  return addRoleMode ? (
    <SnowflakeAddRole
      accountOptions={ options }
      snowflake={ snowflake }
      onRoleAdded={ role => {
        setError('');
        setAddRoleMode(false);
        snowflake.setActiveCredential(role.uid);
      } }
      onCanceled={ () => { 
        setError('');
        setAddRoleMode(false);
      } }
    />
  ) : (
    <div 
      className={ `resource-limit credential-control ${!options.length ? 'disabled': ''}` } 
      id="rstudio_group_snowflake_account"
      { ...!options.length && { inert: 'true' } }
    >
      <label htmlFor={ id }>Snowflake Role</label> 
      <SnowflakeLogo/>
      <div className="flex snowflake-roles-wrapper">
        <div>
          <button 
            className='btn btn-secondary refresh-roles'
            onClick={ onRefreshRoles }
            title="Refresh roles"
          >
            <i className="bi bi-arrow-clockwise"/>
          </button>
        </div>
        { select }
      </div>
      <div className="credential-actions">
        <button
          data-action="add-role"
          className='btn btn-secondary'
          onClick={ () => { 
            setError('');
            setAddRoleMode(true); 
          } }
        >
          Add Role
        </button>
        <button 
          data-action="sign-in"
          className={ `btn ${!signInDisabled ? 'btn-primary' : 'btn-secondary'}` }
          disabled={ signInDisabled }
          style={ { pointerEvents: authenticated ? 'none' : undefined } }
          onClick={ onSignIn }
        >
          { signInText }
        </button>
        <Show when={ pending }>
          <button 
            title="Cancel sign-in" 
            data-action="cancel-sign-in"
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
        <Errors error={ error }/>
      </Show>
      <Show when={ !roles.length }>
        <div className="decoration">Snowflake accounts and roles are not configured</div>
      </Show>
    </div>
  );
}

export const SnowflakeLogo = ({ grey }: { grey?: boolean }) => 
  <img 
    alt="" 
    src={ logoUrl }
    style={ { filter: grey ? 'saturate(0)' : undefined } } 
    className="vendor-logo" 
    aria-hidden="true"
  />;
