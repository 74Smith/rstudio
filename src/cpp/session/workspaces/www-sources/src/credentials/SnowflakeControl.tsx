import React, { useMemo } from 'react';
import { Snowflake } from './Snowflake';
import { SnowflakeAccount } from 'launcher/LauncherModel';
import { useEffect, useState } from 'react';
import { prettifyName } from '../client/Formatter';
import { Show } from '../comps/Show';

import './Credentials.css';
import logoUrl from '../images/snowflake-bug-color-rgb.svg';

export interface SnowflakeControlProps {
  accountId?: string
  snowflake?: Snowflake
  show?: boolean
  onChange: (id: string, role: string, authenticated: boolean) => void
}

export function SnowflakeControl({ 
  accountId: propAccountId,
  snowflake: propSnowflake,
  show,
  onChange 
}: SnowflakeControlProps) {

  const id = 'rstudio_label_snowflake_account';

  const [ snowflake ] = useState(propSnowflake || new Snowflake());

  const [ accounts, setAccounts ] = useState([ ...snowflake.credentials ]);
  const [ accountId, setAccountId ] = useState(propAccountId ?? (snowflake.getDefaultCredential() || ''));

  const [ pending, setPending ] = useState(snowflake.pendingSignIns.has(accountId));
  const [ error, setError ] = useState('');

  const authenticated = useMemo(() => {
    const account = accounts.find(account => account.accountId === accountId);
    if (!account) { return false; }
    return account.authenticated;
  }, [ accounts, accountId ]);

  useEffect(() => {
    if (!accounts.length) { return; }
    const account = accounts.find(account => account.accountId === accountId);
    if (!account) { return; }
    onChange(accountId, account.role, account.authenticated);
  }, [ accounts, accountId, onChange ]);

  useEffect(() => {
    setPending(snowflake.pendingSignIns.has(accountId));
  }, [ accountId, snowflake ]);

  useEffect(() => {
    if (typeof propAccountId === 'undefined') { return; }
    setAccountId(propAccountId);
  }, [ propAccountId ]);

  useEffect(() => {
    const onEndSignIn = (account: SnowflakeAccount, authenticated?: boolean) => {
      setPending(snowflake.pendingSignIns.has(accountId));
      if (typeof authenticated === 'undefined') { return; }
      onChange(account.accountId, account.role, authenticated);
    };

    snowflake.on('end-sign-in', onEndSignIn);

    return () => {
      snowflake.off('end-sign-in', onEndSignIn);
    };
  }, [ snowflake, accountId, onChange ]);

  useEffect(() => {
    const onError = (error: string) => {
      setError(error);
    };

    const onCredentials = (accounts: SnowflakeAccount[]) => {
      setAccounts([ ...accounts ]);
    };

    snowflake.on('credentials', onCredentials);
    snowflake.on('error', onError);

    snowflake.init();

    return () => {
      snowflake.off('credentials', onCredentials);
      snowflake.off('error', onError);
    };
  }, [ snowflake ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    setError('');
    const id = evt.currentTarget.value;
    if (!id) {
      onChange(id, '', true);
      return;
    }

    const account = accounts.find(account => account.accountId === id);
    if (!account) { return; }
    onChange(id, account.role, account.authenticated);
  };

  const onClick = () => {
    if (pending || authenticated) { return; }

    setError('');
    setPending(true);
    snowflake.signIn(accountId);
  };

  return (!accounts.length && !show) ? null :
    (
      <div 
        className={ `resource-limit credential-control ${!accounts.length ? 'disabled': ''}` } 
        id="rstudio_group_snowflake_account"
        { ...!accounts.length && { inert: 'true' } }
      >
        <label htmlFor={ id }>Snowflake Account</label> 
        <img className="vendor-logo" src={ logoUrl }/>
        <select
          id={ id }
          value={ accountId }
          onInput={ onInput }
          style={ { flex: 1 } }
        >
          { accounts.map(account => 
            <option key={ account.accountId } value={ account.accountId }>
              { account.display_name || prettifyName(account.accountId) }
            </option>
          ) }
          <option value="">None</option>
        </select>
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
