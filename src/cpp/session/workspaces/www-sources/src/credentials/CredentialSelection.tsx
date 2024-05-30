import React, { useCallback, useContext, useEffect, useMemo, useRef, useState } from 'react';
import LauncherClient from '../launcher/LauncherClient';
import { LauncherContext } from '../launcher/LauncherProvider';
import { AwsControl, AwsLogo } from './AwsControl';
import { DatabricksControl, DatabricksLogo } from './DatabricksControl';
import { SnowflakeControl, SnowflakeLogo } from './SnowflakeControl';
import { Show } from '../comps/Show';

import './CredentialSelection.css';

export interface CredentialSelectionProps {
  launcherClient?: LauncherClient 
}

export function CredentialSelection({
  launcherClient: propClient,
  ...rest
}: CredentialSelectionProps & React.HTMLAttributes<HTMLDivElement>) {

  const contextClient = useContext(LauncherContext);

  const launcherClient = useMemo(() => propClient || contextClient || new LauncherClient({}), [ propClient, contextClient ]);

  const providers = useMemo(() => [ launcherClient.aws, launcherClient.databricks, launcherClient.snowflake ], [ launcherClient ]);
  const [ showProviders, setShowProviders ] = useState<boolean[]>([]); 
  const [ usingProviders, setUsingProviders ] = useState<boolean[]>([]);
  const [ activeCredentials, setActiveCredentials ] = useState<(string|undefined)[]>([]);
  const [ canAuthenticate, setCanAuthenticate ] = useState<boolean[]>([]);

  const mainRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const onCredentials = providers.map((_, index) => 
      (credentials: unknown[]) => {
        setShowProviders(showProviders => showProviders.with(index, !!credentials.length));
        setCanAuthenticate(canAuth => canAuth.with(index, providers[index].canAuthenticate()));
      }
    );

    const onUse = providers.map((_, index) => 
      (use: boolean) => {
        setUsingProviders(usingProviders => usingProviders.with(index, use));
      }
    );

    const onSetActiveCredential = providers.map((_, index) => 
      (credential?: string) => {
        setActiveCredentials(activeCredentials => activeCredentials.with(index, credential));
        setCanAuthenticate(canAuth => canAuth.with(index, providers[index].canAuthenticate()));
      }
    );

    setShowProviders(providers.map(provider => !!provider.credentials.length));
    setUsingProviders(providers.map(provider => provider.use));
    setActiveCredentials(providers.map(provider => provider.activeCredential));
    setCanAuthenticate(providers.map( (provider => provider.canAuthenticate())));

    for (const [ index, provider ] of providers.entries()) { 
      provider.on('credentials', onCredentials[index]); 
      provider.on('set-use-credential', onUse[index]); 
      provider.on('set-active-credential', onSetActiveCredential[index]); 
    }

    return () => {
      for (const [ index, provider ] of providers.entries()) {
        provider.off('credentials', onCredentials[index]); 
        provider.off('set-use-credential', onUse[index]); 
        provider.off('set-active-credential', onSetActiveCredential[index]); 
      }
    };
  }, [ launcherClient, providers ]);

  const onKeyDown = useCallback((evt: React.KeyboardEvent<HTMLDivElement>) => {
    switch (evt.key) {
    case 'ArrowLeft': {
      evt.preventDefault();
      const prevButton = mainRef.current?.querySelector('button:is(:focus, :focus-visible)')?.previousElementSibling as HTMLElement;
      if (prevButton) { prevButton.focus(); }
      break;
    }
    case 'ArrowRight': {
      evt.preventDefault();
      const nextButton = mainRef.current?.querySelector('button:is(:focus, :focus-visible)')?.nextElementSibling as HTMLElement;
      if (nextButton) { nextButton.focus(); }
      break;
    }
    case 'End': {
      evt.preventDefault();
      const lastButton = mainRef.current?.lastElementChild as HTMLElement;
      if (lastButton) { lastButton.focus(); }
      break;
    }
    case 'Home': {
      evt.preventDefault();
      const firstButton = mainRef.current?.firstElementChild as HTMLElement;
      if (firstButton) { firstButton.focus(); }
      break;
    } }
  }, [ mainRef ]);

  return (
    <Show when={ showProviders.some(show => show) }>
      <div 
        { ...rest } 
        ref={ mainRef } 
        className="credential-selection"
        tabIndex={ -1 }
        onKeyDown={ onKeyDown }
      >
        <Show when={ showProviders[0] }>
          <SelectButton
            logo={ <AwsLogo/> }
            name={ providers[0].getCredentialName(activeCredentials[0]) }
            active={ usingProviders[0] }
            canAuthenticate={ canAuthenticate[0] }
            onClick={ useCallback(()=> { 
              providers[0].setUseCredential(!usingProviders[0]);
            }, [ providers, usingProviders ]) }
            select={ <AwsControl 
              select 
              aws={ launcherClient.aws } 
            /> }
            aria-label="Select AWS Credential"
          />
        </Show>
        <Show when={ showProviders[1] }>
          <SelectButton
            logo={ <DatabricksLogo/> }
            name={ providers[1].getCredentialName(activeCredentials[1]) }
            active={ usingProviders[1] }
            canAuthenticate={ canAuthenticate[1] }
            onClick={ useCallback(()=> { 
              providers[1].setUseCredential(!usingProviders[1]);
            }, [ providers, usingProviders ]) }
            select={ <DatabricksControl 
              select 
              databricks={ launcherClient.databricks } 
            /> }
            aria-label="Select Databricks Credential"
          />
        </Show>
        <Show when={ showProviders[2] }>
          <SelectButton
            logo={ <SnowflakeLogo/> }
            name={ providers[2].getCredentialName(activeCredentials[2]) }
            active={ usingProviders[2] }
            canAuthenticate={ canAuthenticate[2] }
            onClick={ useCallback(()=> { 
              providers[2].setUseCredential(!usingProviders[2]);
            }, [ providers, usingProviders ]) }
            select={ <SnowflakeControl 
              select 
              snowflake={ launcherClient.snowflake }
            /> }
            aria-label="Select Snowflake Credential"
          />
        </Show>
      </div>
    </Show>
  );

}

interface SelectButtonProps {
  defaultRole?: string
  logo: React.ReactNode
  select: React.ReactNode
  name: React.ReactNode 
  canAuthenticate?: boolean
  active?: boolean
}

function SelectButton({ 
  logo,
  select,
  name,
  active,
  canAuthenticate,
  ...rest 
}: SelectButtonProps & React.HTMLAttributes<HTMLButtonElement>) {

  return (
    <button 
      className={ `${active ? 'active' : ''} ${canAuthenticate ? 'not-signed-in' : ''}` } 
      { ...rest } 
      aria-selected={ active }
    >
      <div 
        className="credential-background"
        tabIndex={ -1 }
        onClick={ evt => { evt.stopPropagation(); } }
      >
        { select }
      </div>
      <div className="credential-foreground">
        { logo }
        <div className="credential-name">{ name }</div>
        <Show when={ canAuthenticate }>
          <div className="credential-sign-in-indicator">
            <i className="bi bi-box-arrow-in-right"/>
          </div>
        </Show>
      </div>
      <div className="flex drop-down-button" >
        <svg viewBox="0 0 10 5">
          <path d="M 0 0 L 10 0 L 5 5z" /> 
        </svg>
      </div>
    </button>
  );
}
