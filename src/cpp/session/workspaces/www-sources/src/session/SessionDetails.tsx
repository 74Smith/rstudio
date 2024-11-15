/*
 * SessionDetails.tsx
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

import React, { useEffect, useMemo, useState } from 'react';
import Modal from '../comps/Modal';
import HomepageClient from '../client/HomepageClient';
import { ISession } from '../client/Interface';
import { sessionStatus } from '../client/Status';
import { SessionExpirationData } from '../client/SessionExpiration';
import { Show } from '../comps/Show';

interface ISessionDetailsProps {
   session: ISession;
   remote?: HomepageClient
}

export default function SessionDetails ({ session, remote }: ISessionDetailsProps) {

  const [ modalVisible, setModalVisible ] = useState(false);
  const [ expirationData, setExpirationData ] = useState<SessionExpirationData | undefined>(remote?.sessionExpiration.expirationData.get(session.id));

  useEffect(() => {
    if (!remote) { return; }

    const onUpdateExpirations = (data: Map<string, SessionExpirationData>) => {
      const expiration = data.get(session.id);
      if (!expiration) { return; }
      setExpirationData({ ...expiration });
    };

    const onRemoveExpirationData = (sessionIds: Set<string>) => {
      if (!sessionIds.has(session.id)) { return; }
      setExpirationData(undefined);
    };

    remote.sessionExpiration.on('updated-expirations', onUpdateExpirations);
    remote.sessionExpiration.on('removed-expirations', onRemoveExpirationData);

    return () => {
      remote.sessionExpiration.off('updated-expirations', onUpdateExpirations);
      remote.sessionExpiration.off('removed-expirations', onRemoveExpirationData);
    };

  }, [ session, remote ]);

  const suspended = !session.running && !session.executing && session.formatted.get('suspended_size');
  const status = sessionStatus(session);

  const expirationTime = useMemo(() => expirationData?.expirationTime, [ expirationData ]);

  return (
    <>
      <table className="session-details">
        <tbody>
          <tr>
            <th>Name</th>
            <td>{ session.display_name }
            </td>
          </tr>
          { session.working_dir ?
            <tr>
              <th>Working Dir</th>
              <td>{ session.working_dir }</td>
            </tr>
            :
            null
          }
          { session.r_version ?
            <tr>
              <th>R Version</th>
              <td>R { session.r_version } 
                { session.r_version_label ? '(' + session.r_version_label + ')' : '' }
              </td>
            </tr>
            :
            null
          }
          <tr>
            <th>Status</th>
            <td>
              <span 
                className="status-tag"
                style={ {
                  '--status-col': status.color || 'var(--grey50)'
                } as React.CSSProperties }
              >
                { status.title }
              </span>
            </td>
          </tr>
          { suspended ?
            <tr>
              <th>Suspended Size</th>
              <td>{ session.formatted.get('suspend_size') }</td>
            </tr>
            :
            null
          }
          <tr>
            <th>Created</th>
            <td>{ session.formatted.get('created') }</td>
          </tr>
          { session.formatted.get('last_used') ?
            <tr>
              <th>Last Used</th>
              <td>{ session.formatted.get('last_used') }</td>
            </tr>
            :
            null
          }
          <Show when={ expirationTime }>
            <tr>
              <th>Expires</th>
              <td>{ new Date(expirationTime!).toLocaleString() }</td>
            </tr>
          </Show>
        </tbody>
      </table>
      { !!remote && 
        <button
          id="force-quit-session"
          style={ {
            borderColor: 'var(--d-red)',
            color: 'var(--black)',
            marginTop: '1em',
            marginLeft: '10px'
          } as React.CSSProperties }
          onClick={ () => { setModalVisible(true); } }
        >
          Force Quit
        </button> 
      }
      <Modal
        title="Force Quit Session"
        contents={ `Are you sure you want to force quit "${session.display_name}"? This operation is destructive and may result in an unpredictable state.` }
        cancellable
        visible={ modalVisible }
        acceptText='Cancel'
        cancelText='Force Quit'
        onDismiss={ (accepted, _checked, _input, escaped) => {
          setModalVisible(false);
          if (accepted || escaped) { return; }
          remote?.performSessionOp('kill', [ session.id ], () => { /* do nothing */ },  () => { /* do nothing */ });
        } }
      />
        
    </>
  );
}
