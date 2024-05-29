import React, { useMemo } from 'react';
import { Snowflake } from './Snowflake';
import { SnowflakeAccount } from 'launcher/LauncherModel';
import { useEffect, useState } from 'react';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';

import './Credentials.css';
import logoUrl from '../images/snowflake_logo.svg';

export interface SnowflakeControlProps {
  snowflake?: Snowflake
  show?: boolean
  select?: boolean
  canUse?: boolean
}

export function SnowflakeControl({ 
  snowflake: propSnowflake,
  show,
  ...props
}: SnowflakeControlProps) {

  const id = 'rstudio_label_snowflake_account';

  const [ snowflake ] = useState(propSnowflake || new Snowflake());

  const [ accounts, setAccounts ] = useState(
    snowflake.credentials.filter(account => props.canUse ? snowflake.canUse(account.role) : true)
  );
  const [ accountId, setAccountId ] = useState(snowflake.activeCredential ?? (snowflake.getDefaultCredential() || ''));

  const [ pending, setPending ] = useState(snowflake.pendingSignIns.has(accountId));
  const [ error, setError ] = useState('');

  const authenticated = useMemo(() => {
    const account = accounts.find(account => account.accountId === accountId);
    if (!account) { return false; }
    return account.authenticated;
  }, [ accounts, accountId ]);

  useEffect(() => {
    setPending(snowflake.pendingSignIns.has(accountId));
  }, [ accountId, snowflake ]);

  useEffect(() => {
    const onEndSignIn = () => {
      setPending(snowflake.pendingSignIns.has(accountId));
    };

    const onSetActive = (id?: string) => {
      setAccountId(id || '');
    };

    snowflake.on('end-sign-in', onEndSignIn);
    snowflake.on('set-active-credential', onSetActive);

    return () => {
      snowflake.off('end-sign-in', onEndSignIn);
      snowflake.off('set-active-credential', onSetActive);
    };
  }, [ snowflake, accountId ]);

  useEffect(() => {
    const onError = (error: string) => {
      setError(error);
    };

    const onCredentials = (accounts: SnowflakeAccount[]) => {
      setAccounts(accounts.filter(account => props.canUse ? snowflake.canUse(account.accountId) : true));
      setAccountId(id => id ?? (snowflake.getDefaultCredential() || ''));
    };

    snowflake.on('credentials', onCredentials);
    snowflake.on('error', onError);

    snowflake.init();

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

  const onClick = () => {
    if (pending || authenticated) { return; }

    setError('');
    setPending(true);
    snowflake.signIn(accountId);
  };

  const select = (
    <select
      id={ id }
      value={ accountId }
      onInput={ onInput }
    >
      { accounts.map(account => 
        <option key={ account.accountId } value={ account.accountId }>
          { account.display_name || prettifyName(account.accountId) }
        </option>
      ) }
      <option value="">None</option>
    </select>
  );

  if (props.select) { return select; }

  return (!accounts.length && !show) ? null :
    (
      <div 
        className={ `resource-limit credential-control ${!accounts.length ? 'disabled': ''}` } 
        id="rstudio_group_snowflake_account"
        { ...!accounts.length && { inert: 'true' } }
      >
        <label htmlFor={ id }>Snowflake Account</label> 
        <SnowflakeLogo/>
        { select }
        <button 
          className={ `btn ${(accountId && !pending) ? 'btn-primary' : 'btn-secondary'}` }
          disabled={ !accountId || pending }
          style={ { pointerEvents: authenticated ? 'none' : undefined } }
          onClick={ onClick }
        >
          { authenticated ? 'Signed In' : (error ? 'Retry' : (pending ? 'Signing in...' : 'Sign In')) }
        </button>
        <Show when={ error }>
          <div className="decoration error">
            { error }
          </div>
        </Show>
      </div>
    );
}

export const SnowflakeLogo = () => <img className="vendor-logo" src={ logoUrl }/>;
