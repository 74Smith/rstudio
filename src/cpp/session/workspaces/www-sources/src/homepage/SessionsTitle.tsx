import { IModel } from 'client/Interface';
import React from 'react';

export interface SessionTitleProps {
  enabled: boolean
  model: IModel
  onLaunchSession: () => void
  onSuspendAll: () => void
  onShutdownAll: () => void
}

export function SessionsTitle(props: SessionTitleProps): JSX.Element {
  const { enabled, model, onLaunchSession, onSuspendAll, onShutdownAll } = props;
  return (
    <div className="sectionTitle flex">
      <div id="sessionsListTitle" role="heading" aria-level={ 2 }>
        Sessions
      </div>
      { !enabled ? null : (
        <div className="actionBar inline showTitles">
          { model.remaining_sessions > 0 && (
            <button
              id="newSessionBtn"
              className="action emphasize"
              type="button"
              aria-labelledby="newSessionBtnLabel"
              onClick={ onLaunchSession }
              style={ { padding: '0 0.3em' } }
            >
              <span className="bi bi-plus" style={ { color: 'var(--fg-primary)', fontSize: '18pt' } }></span>
              <span id="newSessionBtnLabel" className="actionTitle">New Session</span>
            </button>
          ) }
          { model.has_sessions && (
            <div style={ { display: 'inline-block' } }>
              <button
                id="suspendAllBtn"
                className="action"
                type="button"
                aria-labelledby="suspendAllBtnLabel"
                onClick={ onSuspendAll }
                style={ { padding: 0 } }
              >
                <span className="infoIcon bi-pause-circle"></span>
                <span id="suspendAllBtnLabel" className="actionTitle">Suspend All</span>
              </button>
              <button
                id="quitAllBtn"
                className="action"
                type="button"
                aria-labelledby="quitAllBtnLabel"
                onClick={ onShutdownAll }
                style={ { padding: 0 } }
              >
                <span className="infoIcon bi-power"></span>
                <span id="quitAllBtnLabel" className="actionTitle">Quit All</span>
              </button>
            </div>
          ) }
        </div>
      ) }
    </div>
  );
}
