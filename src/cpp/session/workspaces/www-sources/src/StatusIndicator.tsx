import React, { useState, useRef } from 'react';
import { IJobState, ISessionState } from './client/Status';

import FloatingMenu, { MenuItem } from './comps/Menu';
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
      { status.title }
      { !status.decoration ? null :
        <div className={ `decoration ${status.decoration}` }/>
      }
    </span>
  );
}
