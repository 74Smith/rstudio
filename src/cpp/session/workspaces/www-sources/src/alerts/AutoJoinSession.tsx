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
import { AUTO_JOIN_LONG as AJL, AUTO_JOIN_VERY_LONG as AJVL } from '../client/Timing';
import alert, { dismissAlert } from './Alerts';

import HomepageClient from '../client/HomepageClient';
import React from 'react';

export function showAutoJoinAlert(client: HomepageClient, newSession?: INewSession | null) {
  if (newSession) {
    const title = newSession.name ? `Auto-joining "${newSession.name}"` : 'Auto-joining session';
    const description = newSession.name ? `"${newSession.name}" will be auto-joined when ready.` : 'Session will be auto-joined when ready.';
    const style = {
      border: '1px solid var(--grey35)',
      padding: '0.2em',
      display: 'inline-block',
      textTransform: 'uppercase',
      borderRadius: '4px',
      backgroundColor: 'rgb(var(--black-s),15%)'
    } as React.CSSProperties;

    const diff = Date.now() - newSession.when;
    // show either minutes or seconds as a single number
    const formattedTime = diff < 60_000 ? `${Math.floor(diff / 1000)} s` : `${Math.floor(diff / 60_000)} m`;

    alert({
      title,
      description,
      type: diff < AJL ? 'info' : ( diff < AJVL ? 'warn' : 'error'),
      dismissText: 'Cancel Auto-join',
      children: (
        <>
          { diff < AJL ? null :
            <div style={ { marginTop: '0.5em' } }>Session is taking { diff < AJVL ? 'slightly' : 'much' } longer than usual to start ({ formattedTime })</div>
          }
          <div style={ { marginTop: '0.5em' } }>Press <span style={ style }>Escape</span> or click &ldquo;Cancel Auto-join&rdquo; to cancel</div>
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
