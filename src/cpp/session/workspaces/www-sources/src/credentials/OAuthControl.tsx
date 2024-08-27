import React, { useEffect, useState } from 'react';
import { Credential, canAuthenticate } from './Credential';
import { Show } from '../comps/Show';

import './Credentials.css';

export interface OAuthControlProps<T> {
  title: string
  credential: Credential<T>
  credentialId: string
}

export function OAuthControl<T>({
  title,
  credential,
  credentialId
}: OAuthControlProps<T>) {

  const [ pending, setPending ] = useState(credential.pending(credentialId));
  const [ error, setError ] = useState('');
  const [ canAuth, setCanAuth ] = useState(credential.canAuthenticate(credentialId));
  const [ authenticated, setAuthenticated ] = useState(false);

  useEffect(() => {
    const updateAuthenticated = () => {
      const [ , cred ] = credential.getCredential(credentialId);
      if (!cred || !canAuthenticate(cred)) { 
        setAuthenticated(false);
        return; 
      }
      setAuthenticated(cred.authenticated);
    };

    const onSignInEvent = () => {
      setPending(credential.pending(credentialId));
      setCanAuth(credential.canAuthenticate(credentialId));
      updateAuthenticated();
    };

    setPending(credential.pending(credentialId));
    updateAuthenticated();

    credential.on('start-sign-in', onSignInEvent);
    credential.on('credentials', onSignInEvent);

    return () => {
      credential.off('start-sign-in', onSignInEvent);
      credential.off('credentials', onSignInEvent);
    };
  }, [ credential, credentialId ]);


  const onClick = () => {
    if (pending) { return; }

    if (authenticated) {
      credential.signOut(credentialId);
      return;
    }

    setError('');
    credential.signIn(credentialId);
  };

  const onCancel = () => {
    setError('');
    credential.cancelSignIn(credentialId);
  };


  return (
    <div className="oauth-control">
      <div className={ `oauth-control-title ${authenticated ? 'authenticated' : ''}` }>
        { title }
      </div>
      <Show when={ canAuth || authenticated }>
        <button 
          data-action="sign-in"
          className={ `btn ${(authenticated) ? 'btn-primary' : 'btn-default'}` }
          disabled={ pending }
          style={ { pointerEvents: undefined } }
          onClick={ onClick }
        >
          { authenticated ? 'Sign Out' : (error ? 'Retry' : (pending ? 'Signing In...' : 'Sign In')) }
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
    </div>
  );
}
