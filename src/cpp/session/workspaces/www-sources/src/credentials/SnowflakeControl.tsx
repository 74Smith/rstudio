import React, { useMemo } from 'react';
import { Snowflake } from './Snowflake';
import { SnowflakeRole, SnowflakeAccountOptions } from 'launcher/LauncherModel';
import { SnowflakeAddRole } from './SnowflakeAddRole';
import { useEffect, useState } from 'react';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';
import { isAuthenticated } from './Credential';

import './Credentials.css';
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
  const [ roleSelectValue, setRoleSelectValue ] = useState<string|undefined>(snowflake.activeCredential || snowflake.getDefaultCredential());

  const [ pending, setPending ] = useState(roleSelectValue ? snowflake.pending(roleSelectValue) : false);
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
    if (roleSelectValue === undefined) return false;
    return pending || authenticated;
  }, [ roleSelectValue, pending, authenticated ]);

  const signInText = useMemo(() => {
    if (authenticated) {
      return 'Signed In';
    } else if (error) {
      return 'Retry';
    } else if (pending) {
      return 'Signing in...';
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
    // if the active snowflake credential is undefined, set it to the first credential now
    if ( snowflake.activeCredential === undefined && options.length > 0 ) {
      snowflake.setActiveCredential(options[0].roles[0].uid);
    }
  }, [ snowflake, options ]);

  useEffect(() => {
    if (!roleSelectValue) { return; }
    setPending(snowflake.pending(roleSelectValue));
  }, [ roleSelectValue, snowflake ]);

  useEffect(() => {
    const onEndSignIn = () => {
      if (!roleSelectValue) { return; }
      setPending(snowflake.pending(roleSelectValue));
    };

    const onSetActive = (id?: string) => {
      setRoleSelectValue(id);
    };

    snowflake.on('end-sign-in', onEndSignIn);
    snowflake.on('set-active-credential', onSetActive);

    return () => {
      snowflake.off('end-sign-in', onEndSignIn);
      snowflake.off('set-active-credential', onSetActive);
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
      { select }
      <div className="credential-actions">
        <button
          className='btn btn-secondary'
          onClick={ () => { 
            setError('');
            setAddRoleMode(true); 
          } }
        >
          Add Role
        </button>
        <button 
          className={ `btn ${(!signInDisabled && !authenticated) ? 'btn-primary' : 'btn-secondary'}` }
          disabled={ signInDisabled }
          style={ { pointerEvents: authenticated ? 'none' : undefined } }
          onClick={ onSignIn }
        >
          { signInText }
        </button>
        <Show when={ pending }>
          <button 
            title="Cancel sign-in" 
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

export const SnowflakeLogo = ({ grey }: { grey?: boolean }) => 
  <img 
    alt="" 
    src={ logoUrl }
    style={ { filter: grey ? 'saturate(0)' : undefined } } 
    className="vendor-logo" 
    aria-hidden="true"
  />;
