/*
 * StatusIndicator.tsx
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

import React, { useState, useRef } from 'react';
import { IJobState, ISessionState } from '../client/Status';

import FloatingMenu, { MenuItem } from '../comps/Menu';
import './StatusIndicator.css';

export interface StatusIndicatorProps {
  status: ISessionState | IJobState
}

export default function StatusIndicator({ status }: StatusIndicatorProps): JSX.Element {

  const [ menuVisible, setMenuVisible ] = useState(false);
  const mainRef = useRef<HTMLSpanElement>(null);

  const handleOnDismiss = () => {
    setMenuVisible(false);
  };

  const handleOnMouseEnter = () => {
    setMenuVisible(true);
  };

  return (
    <span
      className={ `status-tag ${status.name.toLowerCase()}` }
      style={ {
        '--status-col': status.color || 'var(--grey50)',
        borderBottomLeftRadius: menuVisible ? 0 : '',
        borderBottomRightRadius: menuVisible ? 0 : ''
      } as React.CSSProperties }
      ref={ mainRef }
      onMouseEnter={ handleOnMouseEnter }
      onMouseLeave={ handleOnDismiss }
    >
      { !menuVisible ? null :
        <FloatingMenu
          className="theme-control"
          visible={ menuVisible }
          nodeRef={ mainRef }
          active="0"
          modal={ false }
          onDismiss={ handleOnDismiss }
        >
          <MenuItem index="0">
            <div 
              className="status-indicator"
              style={ {
                '--status-col': status.color || 'var(--grey50)',
                maxWidth: '33vw'
              } as React.CSSProperties }
            >
              <div style={ { lineHeight: '1.25em' } }>{ 
                status.description.split('\n').map((line, ind) => <p key={ ind }>{ line }</p>)
              }</div>
            </div>
          </MenuItem>
        </FloatingMenu>
      }
      <span>{ status.title }</span>
      { !status.decoration ? null :
        <div className={ `decoration ${status.decoration}` }/>
      }
    </span>
  );
}
