import React, { CSSProperties, useCallback, useContext, useEffect, useMemo, useRef, useState } from 'react';
import LauncherClient from '../launcher/LauncherClient';
import { LauncherContext } from '../launcher/LauncherProvider';
import { AwsControl, AwsLogo } from './AwsControl';
import { Credential } from './Credential';
import { DatabricksControl, DatabricksLogo } from './DatabricksControl';
import { SnowflakeControl, SnowflakeLogo } from './SnowflakeControl';
import { Show } from '../comps/Show';

import './CredentialSelection.css';
import lockCircleFillIcon from '../images/lock-circle-fill.svg';

export interface CredentialSelectionProps {
  launcherClient?: LauncherClient 
}

export function CredentialSelection({
  launcherClient: propClient,
  ...rest
}: CredentialSelectionProps & React.HTMLAttributes<HTMLDivElement>) {

  const contextClient = useContext(LauncherContext);

  const launcherClient = useMemo(() => propClient || contextClient || new LauncherClient({}), [ propClient, contextClient ]);

  const providers = useMemo(() => [ launcherClient.aws, launcherClient.databricks, launcherClient.snowflake ] as Credential[], [ launcherClient ]);
  const logos = useMemo(() => [ AwsLogo, DatabricksLogo, SnowflakeLogo ], []);
  const [ showProviders, setShowProviders ] = useState(providers.some(provider => !!provider.credentials.length)); 

  const mainRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const onCredentials = () => setShowProviders(providers.some(provider => !!provider.credentials.length));

    for (const provider of providers) { 
      provider.on('credentials', onCredentials); 
    }

    return () => {
      for (const provider of providers) {
        provider.off('credentials', onCredentials); 
      }
    };
  }, [ launcherClient, providers ]);

  return (
    <Show when={ showProviders }>
      <div 
        { ...rest } 
        ref={ mainRef } 
        className="credential-selection"
      >
        <SelectButton
          logo={ logos[0] }
          provider={ providers[0] }
          select={ <AwsControl 
            select 
            aws={ launcherClient.aws } 
          /> }
          id="aws-credential-selection"
          aria-label="AWS Credential Selection"
        />
        <SelectButton
          logo={ logos[1] }
          provider={ providers[1] }
          select={ <DatabricksControl 
            select 
            databricks={ launcherClient.databricks } 
          /> }
          id="databricks-credential-selection"
          aria-label="Databricks Credential Selection"
        />
        <SelectButton
          logo={  logos[2] }
          provider={ providers[2] }
          select={ <SnowflakeControl 
            select 
            snowflake={ launcherClient.snowflake }
          /> }
          id="snowflake-credential-selection"
          aria-label="Snowflake Credential Selection"
        />
      </div>
    </Show>
  );

}

interface SelectButtonProps {
  logo: ({ grey }: { grey?: boolean }) => JSX.Element
  select: React.ReactNode
  provider: Credential
  launcherClient?: LauncherClient
}

function SelectButton({ 
  logo: Logo,
  select,
  provider,
  launcherClient: propClient,
  ...rest 
}: SelectButtonProps & React.HTMLAttributes<HTMLButtonElement>) {

  const contextClient = useContext(LauncherContext);

  const launcherClient = useMemo(() => propClient || contextClient || new LauncherClient({}), [ propClient, contextClient ]);

  const [ showProvider, setShowProvider ] = useState(!!provider.credentials.length);
  const [ showSelection, setShowSelection ] = useState(provider.credentials.length > 1);
  const [ usingProvider, setUsingProvider ] = useState(provider.use);
  const [ activeCredential, setActiveCredential ] = useState(provider.activeCredential);
  const [ canAuthenticate, setCanAuthenticate ] = useState(provider.canAuthenticate());
  const [ credentialExists, setCredentialExists ] = useState(provider.exists());
  const [ pending, setPending ] = useState(provider.pending(activeCredential || ''));

  useEffect(() => {
    const onSignInEvent = () => {
      setPending(provider.pending(activeCredential || ''));
    };

    provider.on('start-sign-in', onSignInEvent); 
    provider.on('end-sign-in', onSignInEvent); 
    
    onSignInEvent();
    setCanAuthenticate(provider.canAuthenticate());
    setCredentialExists(provider.exists());
    setUsingProvider(provider.canUse(activeCredential) ? provider.use : false);

    return () => {
      provider.off('start-sign-in', onSignInEvent); 
      provider.off('end-sign-in', onSignInEvent); 
    };
  }, [ provider, activeCredential ]);

  useEffect(() => {
    const onCredentials = (credentials: unknown[]) => {
      setShowProvider(!!credentials.length);
      setShowSelection(credentials.length > 1);
      setCanAuthenticate(provider.canAuthenticate());
      setCredentialExists(provider.exists());
    };

    const onUse = (use: boolean) => {
      setUsingProvider(use);
    };

    const onSetActiveCredential = (credential?: string) => {
      setActiveCredential(credential);
    };

    provider.on('credentials', onCredentials); 
    provider.on('set-use-credential', onUse); 
    provider.on('set-active-credential', onSetActiveCredential); 

    return () => {
      provider.off('credentials', onCredentials); 
      provider.off('set-use-credential', onUse); 
      provider.off('set-active-credential', onSetActiveCredential); 
    };
  }, [ launcherClient, provider ]);

  const stateIcon = useMemo(() => {
    const style: CSSProperties = { };

    if (pending) {
      return <svg className="credential-state" style={ style } viewBox="0 0 16 16">
        <circle cx="8" cy="8" r="7" fill="none" stroke="var(--primary)" strokeWidth="2" pathLength="100" />
      </svg>;
    }

    let icon = 'bi bi-circle';
    if (usingProvider) {
      icon = 'bi bi-check-circle-fill';
    } else if (canAuthenticate) {
      return <svg className="credential-state" style={ { fill: 'var(--black)' } } viewBox="0 0 16 16">
        <use href={ `${lockCircleFillIcon}#lock-circle-fill` }/>
      </svg>;
    } else if (!credentialExists) {
      style.color = 'var(--red)';
      icon = 'bi bi-exclamation-circle';
    }

    return <i style={ style } className={ `credential-state ${icon}` }/>;
  }, [ usingProvider, canAuthenticate, pending, credentialExists ]);

  const tooltip = useMemo(() => {
    if (!credentialExists) {
      return 'Selected credential is invalid';
    } else if (pending) {
      return `Pending sign-in to ${provider.getCredentialName(activeCredential)}`;
    } else if (canAuthenticate) { 
      return `Not signed in. Click to sign in to ${provider.getCredentialName(activeCredential)}`;
    } else if (usingProvider) {
      return `Enabled. Click to disable ${provider.getCredentialName(activeCredential)}`;
    }     

    return `Disabled. Click to enable ${provider.getCredentialName(activeCredential)}`;
  }, [ usingProvider, canAuthenticate, pending, activeCredential, credentialExists, provider ]);

  const ariaLabel = useMemo(() => {
    if (!credentialExists) {
      return `${rest['aria-label']} - Selected credential is invalid`;
    } else if (pending) { 
      return `${rest['aria-label']} - Pending sign-in`;
    } else if (canAuthenticate) { 
      return `${rest['aria-label']} - Not signed in`;
    } else if (usingProvider) {
      return `${rest['aria-label']} - Enabled`;
    }

    return `${rest['aria-label']} - Disabled`;
  }, [ usingProvider, canAuthenticate, pending, rest, credentialExists ]);

  const notSignedIn = canAuthenticate || !credentialExists;

  return (
    <Show when={ showProvider }>
      <button 
        className={ `${usingProvider ? 'active' : ''} ${notSignedIn ? 'not-signed-in' : ''} ${showSelection ? '' : 'hide-selection'}` } 
        { ...rest } 
        onClick={ useCallback(async ()=> { 
          provider.setUseCredential(!usingProvider);
          if (usingProvider) { return; }
          const credential = provider.activeCredential;
          if (provider.canAuthenticate(credential)) {
            await provider.signIn(credential);
            if (provider.activeCredential !== credential) { return; }
            provider.setUseCredential(true, credential);
          }
        }, [ provider, usingProvider ]) }
        title={ tooltip }
        aria-pressed={ notSignedIn ? undefined: usingProvider }
        aria-label={ ariaLabel }
        aria-describedby={ `${rest.id}-label` }
      >
        <div 
          className="credential-background"
          tabIndex={ -1 }
          onClick={ evt => { evt.stopPropagation(); } }
        >
          <Show when={ showSelection }>
            { select }
          </Show>
        </div>
        <div className="credential-foreground">
          <Logo grey={ notSignedIn }/>
          <div 
            id={ `${rest.id}-label` }
            className="credential-name"
          >
            { provider.getCredentialName(activeCredential) }
          </div>
          { stateIcon }
        </div>
        <Show when={ showSelection }>
          <div className="drop-down-button"/>
        </Show>
      </button>
    </Show>
  );
}
