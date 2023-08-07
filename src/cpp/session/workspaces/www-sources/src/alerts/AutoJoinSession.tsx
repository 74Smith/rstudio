/*
 * AutoJoinSession.tsx
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { INewSession } from '../client/Interface';
import alert, { dismissAlert } from './Alerts';

import HomepageClient from '../client/HomepageClient';
import React from 'react';

export function showAutoJoinAlert(client: HomepageClient, newSession?: INewSession | null) {
  if (newSession) {
    const style = {
      border: '1px solid var(--grey35)',
      padding: '0.2em',
      display: 'inline-block',
      textTransform: 'uppercase',
      borderRadius: '4px',
      backgroundColor: 'rgb(var(--black-s),15%)'
    } as React.CSSProperties;

    const sessionName = newSession.name ? `“${newSession.name}”` : 'Session';

    // Don't leave users hanging on sessions that fail to start. Instead, change
    // the nature of the alert entirely.
    if ([ 'canceled', 'killed', 'failed', 'finished' ].includes(newSession.activity_state ?? '')) {
      alert({
        title: 'Session Failed to Start',
        description: `${sessionName} did not start correctly and cannot be opened.`,
        type: 'error',
        dismissText: 'Close',
        onDismiss: () => client.setPendingAutoJoin()
      }, 'auto-join-session');
      return;
    }

    const diff = Date.now() - newSession.when;
    // show either minutes or seconds as a single number
    const formattedTime = diff < 300_000 ? `${Math.floor(diff / 1000)}\u00A0s` : `${Math.floor(diff / 60_000)}\u00A0m`;

    alert({
      title: 'Starting Session',
      description: `${sessionName} will open when ready. Waiting on session to start (${formattedTime}).`,
      type: 'info',
      dismissText: 'Cancel',
      children: (
        <>
          { !!newSession.status_detail && <><hr/><div style={ { marginTop: '0.5em' } }>{ newSession.status_detail }</div></> }
          <hr/>
          <div style={ { marginTop: '0.5em' } }>Press <span style={ style }>Escape</span> or click &ldquo;Cancel&rdquo; to remain on this page.</div>
        </>
      ),
      onDismiss: () => {
        client.setPendingAutoJoin(); 
      }
    }, 'auto-join-session');
  } else {
    dismissAlert('auto-join-session');
  }
}
