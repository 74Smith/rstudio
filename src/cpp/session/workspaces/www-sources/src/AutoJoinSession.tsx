import { INewSession } from './client/Interface';
import alert, { dismissAlert } from './Alerts';

import HomepageClient from './client/HomepageClient';
import React from 'react';

let onEscape: (evt: KeyboardEvent) => void;

export function showAutoJoinAlert(client: HomepageClient, newSession: INewSession | null) {

  // remove the existing one if it exists
  window.removeEventListener('keyup', onEscape);

  // add an escape key handler to the window
  onEscape = (evt: KeyboardEvent) => {
    if (evt.key === 'Escape') {
      evt.stopPropagation();
      window.removeEventListener('keyup', onEscape);
      client.setPendingAutoJoin();
      dismissAlert('auto-join-session');
    }
  };

  if (newSession) {

    window.addEventListener('keyup', onEscape);

    const description = newSession.name ? `"${newSession.name}" will be auto-joined when ready.` : 'Session will be auto-joined when ready.';
    const style = {
      border: '1px solid var(--grey35)',
      padding: '0.2em',
      display: 'inline-block',
      textTransform: 'uppercase',
      borderRadius: '4px',
      backgroundColor: 'rgb(var(--black-s),15%)'
    } as React.CSSProperties;

    alert({
      title: 'Auto-joining session', 
      description,
      type: 'info',
      dismissText: 'Cancel Auto-join',
      children: (
        <div style={ { marginTop: '0.5em' } }>Press <span style={ style }>Escape</span> or click &ldquo;Cancel Auto-join&rdquo; to cancel</div>
      ),
      onDismiss: () => {
        window.removeEventListener('keyup', onEscape);
        client.setPendingAutoJoin(); 
      }
    }, 'auto-join-session');
  } else {
    window.removeEventListener('keyup', onEscape);
    dismissAlert('auto-join-session');
  }
}
