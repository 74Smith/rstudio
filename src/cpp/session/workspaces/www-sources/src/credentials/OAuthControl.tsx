import React, { useEffect, useMemo, useState } from 'react';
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

  const canAuth = useMemo(() => {
    return credential.canAuthenticate(credentialId);
  }, [ credential, credentialId ]);

  const authenticated = useMemo(() => {
    const [ , cred ] = credential.getCredential(credentialId);
    if (!cred) { return false; }
    if (!canAuthenticate(cred)) { return false; }
    return cred.authenticated;
  }, [ credential, credentialId ]);

  useEffect(() => {
    const onSignInEvent = () => {
      setPending(credential.pending(credentialId));
    };

    const onSetActive = (id?: string) => {
      setPending(credential.pending(id));
    };

    setPending(credential.pending(credentialId));

    credential.on('start-sign-in', onSignInEvent);
    credential.on('end-sign-in', onSignInEvent);
    credential.on('set-active-credential', onSetActive);

    return () => {
      credential.off('start-sign-in', onSignInEvent);
      credential.off('end-sign-in', onSignInEvent);
      credential.off('set-active-credential', onSetActive);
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
      <div className="oauth-control-title">
        { title }
      </div>
      <Show when={ canAuth || authenticated }>
        <button 
          data-action="sign-in"
          className={ `btn ${(credentialId && !pending && !authenticated) ? 'btn-primary' : 'btn-secondary'}` }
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
              borderColor: 'var(--red)',
              minWidth: 36
            } }
            className="btn btn-secondary" 
            onClick={ onCancel }
          >
            &#10005;
          </button>
        </Show>
      </Show>
    </div>
  );
}
