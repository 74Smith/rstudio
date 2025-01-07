import React, { useCallback, useMemo } from 'react';
import { Snowflake, getAccountOptions } from './Snowflake';
import { SnowflakeRole } from 'launcher/LauncherModel';
import { SnowflakeAddRole } from './SnowflakeAddRole';
import { useEffect, useState } from 'react';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';
import { OAuthControl } from './OAuthControl';
import { ProviderSection } from './ProviderSection';
import { DetailReveal, DetailRevealButton, getExpandedState, setExpandedState } from '../comps/DetailReveal';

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
  const [ refreshing, setRefreshing ] = useState(false);

  const [ error, setError ] = useState('');

  const isCurrentRoleDefault = useMemo(() => {
    const role = roles.find(role => role.uid === roleSelectValue);
    return role?.name === '';
  }, [ roles, roleSelectValue ]);


  const options = useMemo(() => {
    return getAccountOptions(roles);
  }, [ roles ]);

  useEffect(() => {
    const onSetActive = (id?: string) => {
      setRoleSelectValue(id || '');
    };

    snowflake.on('set-active-credential', onSetActive);

    return () => {
      snowflake.off('set-active-credential', onSetActive);
    };
  }, [ snowflake, roleSelectValue ]);

  useEffect(() => {
    const onError = (error: string, credential?: string) => {
      if (credential) { return; }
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

  const onRefreshRoles = async () => {
    setError('');
    setRefreshing(true);
    await snowflake.refreshRoles();
    setRefreshing(false);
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
      <ProviderSection
        title={ snowflake.providerName || 'Snowflake' }
        logo={ <SnowflakeLogo/> }
        id="rstudio_group_snowflake_account"
        disabled={ !options.length }
        error={ error }
        clearError={ () => setError('') }
        actions={
          <Show when={ snowflake.refreshAllowed }>
            <button 
              className={ `detail-reveal-button ${refreshing ? 'disabled': ''}` }
              onClick={ onRefreshRoles }
              title="Refresh roles"
            >
              <i className="bi bi-arrow-clockwise"/>
            </button>
          </Show>
        }
      >
        { options.map(account => 
          <SnowflakeAccountControl
            key={ account.id } 
            title={ account.display_name || prettifyName(account.id) }
            snowflake={ snowflake }
            roles={ account.roles }
          >
            <SnowflakeAddRole
              accountId={ account.id }
              displayName={ account.display_name || prettifyName(account.id) }
              snowflake={ snowflake }
            />
          </SnowflakeAccountControl>
        ) }
      </ProviderSection>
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

  const id = useMemo(() => `${snowflake.providerName || 'snowflake'}-${title}`, [ snowflake, title ]);
  const [ expanded, setExpanded ] = useState(getExpandedState(id));

  const onClick = useCallback(() => {
    setExpanded((expanded: boolean) =>  {
      setExpandedState(id, !expanded);
      return !expanded;
    });
  }, [ id ]);

  return (
    <div id={ id } className="snowflake-account">
      <div className="account-title">
        <DetailRevealButton 
          controls={ id }
          expanded={ expanded } 
          onClick={ onClick }
          title={ `${ expanded ? 'Collapse' : 'Expand' } ${ title } controls` }
          aria-label={ `${ expanded ? 'Collapse' : 'Expand' } ${ title } controls` }
        />
        { title }
      </div>
      <div className="oauth-controls">
        <DetailReveal expanded={ expanded }>
          { roles.map(role => 
            <OAuthControl 
              key={ role.uid } 
              title={ role.name || 'Default Role' } 
              credentialId={ role.uid } 
              provider={ snowflake }
            />
          ) }
          { children }
        </DetailReveal>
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

