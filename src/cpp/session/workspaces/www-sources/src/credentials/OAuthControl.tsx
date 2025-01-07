import React, { useEffect, useState } from 'react';
import { Credential, canAuthenticate } from './Credential';
import { Show } from '../comps/Show';
import { Errors } from '../comps/Errors';

import './Credentials.css';

export interface OAuthControlProps<T> {
  title: string
  provider: Credential<T>
  credentialId: string
}

export function OAuthControl<T>({
  title,
  provider,
  credentialId
}: OAuthControlProps<T>) {

  const [ pending, setPending ] = useState(provider.pending(credentialId));
  const [ error, setError ] = useState('');
  const [ canAuth, setCanAuth ] = useState(provider.canAuthenticate(credentialId));
  const [ authenticated, setAuthenticated ] = useState(false);

  useEffect(() => {
    const updateAuthenticated = () => {
      const [ , cred ] = provider.getCredential(credentialId);
      if (!cred || !canAuthenticate(cred)) { 
        setAuthenticated(false);
        return; 
      }
      setAuthenticated(cred.authenticated);
    };

    const onSignInEvent = () => {
      setPending(provider.pending(credentialId));
      setCanAuth(provider.canAuthenticate(credentialId));
      updateAuthenticated();
    };

    const onError = (error: string, credential?: string) => {
      if (!credential) { return; }
      if (credential !== credentialId) { return; }
      setError(error);
    };

    setPending(provider.pending(credentialId));
    updateAuthenticated();

    provider.on('start-sign-in', onSignInEvent);
    provider.on('end-sign-in', onSignInEvent);
    provider.on('error', onError);
    provider.on('credentials', onSignInEvent);

    return () => {
      provider.off('start-sign-in', onSignInEvent);
      provider.off('end-sign-in', onSignInEvent);
      provider.off('error', onError);
      provider.off('credentials', onSignInEvent);
    };
  }, [ provider, credentialId ]);


  const onClick = () => {
    if (pending) { return; }

    setError('');

    if (authenticated) {
      provider.signOut(credentialId);
      return;
    }

    provider.signIn(credentialId);
  };

  const onCancel = () => {
    setError('');
    provider.cancelSignIn(credentialId);
  };

  const id = `${provider.providerName?.toLowerCase() || 'credential'}-${credentialId}`;
  const buttonText = authenticated ? 'Sign Out' : (error ? 'Retry' : (pending ? 'Signing In...' : 'Sign In'));
  const buttonActionPrefix = authenticated ? 'Sign out from' : (error ? 'Retry sign in for' : (pending ? 'Signing in to' : 'Sign in to'));

  return (
    <div className="oauth-control" id={ id }>
      <div 
        className={ `oauth-control-title ${authenticated ? 'authenticated' : ''}` }
        onClick={ onClick }
      >
        { title }
      </div>
      <Show when={ canAuth || authenticated }>
        <button 
          data-action={ authenticated ? 'sign-out' : 'sign-in' }
          className={ `auth-action btn ${(authenticated) ? 'btn-primary' : 'btn-default'} ${pending ? 'pending' : ''}` }
          disabled={ pending }
          style={ { pointerEvents: undefined } }
          onClick={ onClick }
          title={ `${buttonActionPrefix} ${title}` }
          aria-label={ `${buttonActionPrefix} ${title}` }
        >
          <i className={ `bi ${authenticated ? 'bi-box-arrow-left' : 'bi-box-arrow-in-right'}` }/>
          <span>
            { buttonText }
          </span>
        </button>
        <Show when={ pending }>
          <button 
            title="Cancel sign-in" 
            data-action="cancel-sign-in"
            style={ {
              color: 'var(--red)',
              borderLeft: '1px solid var(--grey78)',
              minWidth: 36
            } }
            className="btn btn-default" 
            onClick={ onCancel }
          >
            &#10005;
          </button>
        </Show>
      </Show>
      <Show when={ error }>
        <div style={ { flexBasis: '100%', height: '0.5rem' } }/>
        <Errors error={ error! }/>
      </Show>
    </div>
  );
}
