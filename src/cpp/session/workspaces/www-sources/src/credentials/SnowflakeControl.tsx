import React, { useMemo } from 'react';
import { Snowflake, getAccountOptions } from './Snowflake';
import { SnowflakeRole } from 'launcher/LauncherModel';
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
import { OAuthControl } from './OAuthControl';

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
      return 'Sign Out';
    } else if (error) {
      return 'Retry';
    } else if (pending) {
      return 'Signing In...';
    } else {
      return 'Sign In';
    }
  }, [ authenticated, error, pending ]);

  const options = useMemo(() => {
    return getAccountOptions(roles);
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
    if (pending || !roleSelectValue) { return; }

    if (authenticated) {
      snowflake.signOut(roleSelectValue);
      return;
    }

    setError('');
    setPending(true);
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

  return ( 
    <Show when={ roles.length }>
      <div 
        className={ `resource-limit credential-control ${!options.length ? 'disabled': ''}` } 
        id="rstudio_group_snowflake_account"
        { ...!options.length && { inert: 'true' } }
      >
        <div className="provider-title">
          <SnowflakeLogo/>
          <div className="title-text">
            Snowflake Accounts
          </div>
        </div>
        <div className="snowflake-accounts">
          { options.map(account => 
            <SnowflakeAccountControl
              key={ account.id } 
              title={ account.display_name || prettifyName(account.id) }
              snowflake={ snowflake }
              roles={ account.roles }
            >
              <SnowflakeAddRole
                accountId={ account.id }
                snowflake={ snowflake }
                onRoleAdded={ role => {
                  setError('');
                  snowflake.setActiveCredential(role.uid);
                } }
                onCanceled={ () => { 
                  setError('');
                } }
              />
            </SnowflakeAccountControl>
          ) }
        </div>
        <Show when={ error }>
          <Errors error={ error }/>
        </Show>
      </div>
    </Show>
  );
}

function SnowflakeAccountControl({
  snowflake,
  title,
  roles,
  children
}: {
  snowflake: Snowflake
  title: string
  roles: SnowflakeRole[]
  children?: React.ReactNode
}) {
  return (
    <div className="snowflake-account">
      <div className="account-title">
        { title }
      </div>
      <div className="oauth-controls">
        { roles.map(role => 
          <OAuthControl 
            key={ role.uid } 
            title={ role.name || 'Default Role' } 
            credentialId={ role.uid } 
            credential={ snowflake }
          />
        ) }
        { children }
      </div>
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

