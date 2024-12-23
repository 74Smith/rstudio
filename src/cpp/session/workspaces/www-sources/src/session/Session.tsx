/*
 * Session.tsx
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

import { IJob, INewSession, ISession } from '../client/Interface';
import React, { useEffect, useState, useRef, RefObject, useMemo } from 'react';

import HomepageClient from 'client/HomepageClient';
import { UserAction } from '../client/Events';
import { getTruncatedString } from '../utils';
import { sessionStatus, jobStatus, IJobState } from '../client/Status';
import StatusIndicator from '../comps/StatusIndicator';
import { RealtimeCountdown } from '../comps/RealtimeCountdown';
import { Show } from '../comps/Show';
import { SessionExpirationData } from '../client/SessionExpiration';

import { 
  JupyterLabLogo,
  JupyterNotebookLogo,
  RStudioLogo,
  VSCodeLogo,
  PositronLogo
} from '../comps/Icons';
import { 
  JupyterLab,
  JupyterNotebook,
  RStudio,
  VSCode,
  Positron
} from '../client/Workbenches';

import './Session.css';
import { CSSTransition } from 'react-transition-group';

interface ISessionProps {
   launcher: boolean;
   onQuit: (session: ISession) => void;
   onNavigate: (session: ISession, newTab?: boolean) => void;
   onSuspend: (session: ISession) => void;
   onRelabel: (session: ISession) => void;
   onInfo: (session: ISession, job?: IJob) => void;
   remote: HomepageClient;
   session: ISession;
   lastUserAction?: UserAction
}

function noProp<T extends React.SyntheticEvent>(fn: (e: T) => void): (e: T) => void {
  return (e: T) => {
    e.stopPropagation();
    fn(e);
  };
}

function keyboardConfirm<T extends React.KeyboardEvent>(fn: (e: T) => void): (e: T) => void {
  return (e: T) => {
    if (e.code !== 'Enter' && e.code !== 'Space') { return; }
    e.stopPropagation();
    fn(e);
  };
}

/* CSSTransition updates */
const sizeToContent = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current?.parentElement) return;
  const rect = (ref.current.parentElement).getBoundingClientRect();
  for (const child of ref.current.children as HTMLCollectionOf<HTMLDivElement>) {
    child.style.setProperty('--top', `${rect.top}px`);
    child.style.setProperty('--right', `${document.body.offsetWidth - rect.right}px`);
    child.style.setProperty('--bottom', `${document.body.offsetHeight - rect.bottom}px`);
    child.style.setProperty('--left', `${rect.left}px`);
  }
};

const sizeFull = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current) return;
  for (const child of ref.current.children as HTMLCollectionOf<HTMLDivElement>) {
    child.style.setProperty('--top', ''); 
    child.style.setProperty('--right', '');
    child.style.setProperty('--bottom', '');
    child.style.setProperty('--left', '');
  }
};

const hide = (ref: RefObject<HTMLDivElement>) => {
  if (!ref.current) return;
};

export default function Session({
  launcher,
  onQuit,
  onNavigate,
  onSuspend,
  onRelabel,
  onInfo,
  remote,
  session: propSession,
  lastUserAction: propLastUserAction
}: ISessionProps): JSX.Element | null {

  const overlay = useRef<HTMLDivElement>(null);
  const [ lastUserAction, setLastUserAction ] = useState(propLastUserAction);
  const [ newSession, setNewSession ] = useState(remote.getNewSessions().includes(propSession.id));
  const [ session, setSession ] = useState(propSession);
  const [ status, setStatus ] = useState(sessionStatus(propSession));
  const [ summaryExpanded, setSummaryExpanded ] = useState(false);
  const [ showAutoJoinOverlay, setShowAutoJoinOverlay ] = useState(false);
  const [ showAutoJoinIndicator, setShowAutoJoinIndicator ] = useState(false);
  const [ expirationData, setExpirationData ] = useState<SessionExpirationData | undefined>(remote.sessionExpiration.get(propSession.id));

  useEffect(() => {
    const session = { ...propSession };
    if (lastUserAction) {
      session.activity_state = lastUserAction.name;
      session.last_state_updated = lastUserAction.timestamp;
    }

    setStatus(sessionStatus(session));
    setSession(session);

  }, [ propSession, lastUserAction, launcher ]);

  useEffect(() => {

    const onSetLastUserActions = (actions: Map<string, UserAction>) => {
      const lastUserAction = actions.get(propSession.id);
      setLastUserAction(lastUserAction);
    };

    const onSetNewSessions = (sessionIds: string[]) => {
      setNewSession(sessionIds.includes(propSession.id));
    };

    const onAutoJoinSession = (session: ISession) => {
      setShowAutoJoinOverlay(session.id === propSession.id);
    };
    onAutoJoinSession;

    const onSetPendingAutoJoin = (newSession: INewSession | null) => {
      setShowAutoJoinIndicator(newSession?.id === propSession.id);
    };

    const onUpdateExpirationData = (data: Map<string, SessionExpirationData>) => {
      const expiration = data.get(propSession.id);
      if (!expiration) { return; }
      setExpirationData({ ...expiration });
    };

    const onRemoveExpirationData = (sessionIds: Set<string>) => {
      if (!sessionIds.has(propSession.id)) { return; }
      setExpirationData(undefined);
    };

    remote.on('set-user-actions', onSetLastUserActions);
    remote.on('set-new-sessions', onSetNewSessions);
    remote.on('set-pending-auto-join', onSetPendingAutoJoin);

    remote.sessionExpiration.on('updated-expirations', onUpdateExpirationData);
    remote.sessionExpiration.on('removed-expirations', onRemoveExpirationData);
    
    // this disables the transition effect. This is temporarily commented-out
    // until we add a user pref that allows this to be enabled/disabled by the user
    // remote.addEventListener('auto-join-session', onAutoJoinSession);

    setShowAutoJoinIndicator(remote.isSessionPendingAutoJoin(propSession.id));
    setExpirationData(remote.sessionExpiration.get(propSession.id));

    return (() => {
      remote.off('set-user-actions', onSetLastUserActions);
      remote.off('set-new-sessions', onSetNewSessions);
      remote.off('set-pending-auto-join', onSetPendingAutoJoin);
      // remote.removeEventListener('auto-join-session', onAutoJoinSession);
      remote.sessionExpiration.off('updated-expirations', onUpdateExpirationData);
      remote.sessionExpiration.off('removed-expirations', onRemoveExpirationData);
    });
  }, [ remote, propSession ]);

  const handleOnSuspend = noProp(() => {
    onSuspend(propSession);
  });

  const handleOnNavigate = noProp((e: React.MouseEvent<HTMLElement>) => {
    if (!showAutoJoinOverlay && 
        status.interactionEnabled &&
        status.navigationEnabled &&
        e.button !== 1) {
      onNavigate(propSession); 
    }
  });

  const onMouseUp = () => { /* do nothing */ };

  const handleOnShowInfo = noProp(() => {
    onInfo(propSession); 
  });

  const handleOnRelabel = noProp(() => {
    onRelabel(propSession); 
  });

  const handleOnQuit = noProp(() => {
    onQuit(propSession); 
  });

  const handleOnSummaryExpanded = noProp(() => {
    setSummaryExpanded(!summaryExpanded);
  });

  const nameFormatted = session.formatted.get('display_name') as string;

  let comp = RStudioLogo;
  switch(session.workbench) {
  case JupyterLab:
    comp = JupyterLabLogo;
    break;
  case JupyterNotebook:
    comp = JupyterNotebookLogo;
    break;
  case VSCode:
    comp = VSCodeLogo;
    break;
  case Positron:
    comp = PositronLogo;
    break;
  }

  const icon = React.createElement(comp, { 
    id: `icon-for-${session.id}`,
    style: { 
      alignItems: 'flex-start',
      pointerEvents: 'none'
    },
    tabIndex: -1,
    'aria-label': `${[ RStudio, Positron ].includes(session.workbench) ? `${session.workbench} Pro` : session.workbench } session`,
    'aria-hidden': true
  });

  const statusName = status.name.toLowerCase();
  const running = statusName === 'running';

  const transitionClass = !showAutoJoinOverlay && status.interactionEnabled ? '' : 'transitioning';
  const suspendResumeButton = session.workbench === RStudio && [ 'running', 'suspended' ].includes(statusName) ?
    <button
      aria-label={ `${running ? 'Suspend' : 'Resume'} ${nameFormatted}` }
      className={ `action ${transitionClass}` }
      onClick={ running ? handleOnSuspend : handleOnNavigate }
      style={ { padding: '0px' } }
    >
      <span className={ `infoIcon ${ running ? 'bi-pause-circle' : 'bi-play-circle'}` }></span>
      <span className="actionTitle">{ running ? 'Suspend' : 'Resume' }</span>
    </button>
    : 
    null;


  const sessionLink =
    <a 
      className={ transitionClass }
      rstudio-session-link={ session.url }
      href={ status.navigationEnabled ? session.url : '#' } 
      rel="noreferrer" 
      target="_blank"
      onClick={ e => { e.preventDefault(); } }
      style={ { ...!running && { pointerEvents: 'none' } } }
      aria-label={ `${nameFormatted}, ${session.activity_state}` }
      aria-describedby={ `icon-for-${session.id}` }
    >
      <span className="itemTitle" title={ nameFormatted }>
        { getTruncatedString(nameFormatted) }
      </span>
    </a>;


  const showLauncherSummaryLabel=`${summaryExpanded ? 'Hide' : 'Show'} launcher summary for ${nameFormatted}`;
  const expirationTime = useMemo(() => expirationData?.expirationTime, [ expirationData ]);
  const timeout = useMemo(() => expirationData?.timeout, [ expirationData ]);

  return (
    <div 
      role="listitem" 
      aria-label={ nameFormatted }
      className={ showAutoJoinIndicator ? ' pending-auto-join' : '' } 
    >
      <div 
        className={ `listItem navigable${newSession ? ' new-session' : ''}` }
        onClick={ handleOnNavigate } 
        onMouseUp={ onMouseUp }
      >
        { icon }
        <div className="itemDetails">
          <div className="itemHeader">
            { sessionLink }
            <div className="actionBar inline showTitles smallBar">
              <button
                aria-label={ 'Info on ' + nameFormatted }
                className="action"
                onClick={ handleOnShowInfo }
                style={ { padding: '0px' } }
              >
                <span className="infoIcon bi-info-circle" />
                <span className="actionTitle"> Info</span>
              </button>
              <button
                aria-label={ 'Rename ' + nameFormatted }
                className={ `action ${transitionClass}` }
                onClick={ handleOnRelabel }
                style={ { padding: '0px' } }
              >
                <span className="infoIcon bi-pencil" />
                <span className="actionTitle"> Rename</span>
              </button>
              { suspendResumeButton }
              <button
                aria-label={ 'Quit ' + nameFormatted }
                className="action"
                onClick={ handleOnQuit }
                style={ { padding: '0px' } }
              >
                <span className="infoIcon bi-power" />
                <span className="actionTitle"> Quit</span>
              </button>
            </div>
          </div>
          <div className={ `itemMeta ${transitionClass}` }>
            <div className="itemInfo">
              <StatusIndicator status={ status }/>
              <Show when={ typeof expirationTime === 'number' }>
                <span className="chunk">
                  <RealtimeCountdown 
                    expirationTime={ expirationTime! } 
                    timeoutLength={ timeout } 
                    thresholds={ [
                      {
                        percent: 1.0,
                        abs: 5 * 60 * 1000,
                        show: true,
                        props: {
                          style: {
                            color: 'color-mix(in srgb, var(--red) 80%, var(--black))'
                          }
                        }
                      },
                      {
                        percent: 1.0,
                        abs: 15 * 60 * 1000,
                        show: true,
                        props: {
                          style: {
                            color: 'var(--black)'
                          }
                        }
                      }
                    ] }/>
                </span>
              </Show>
              { session.r_version &&
                session.workbench === RStudio ?
                <span className="chunk">
                  <span>R { session.r_version }</span> 
                  { session.r_version_label ? '(' + session.r_version_label + ')' : null }
                </span>
                :
                null
              }
            </div>
            <div className="itemInfo">
              <span className="chunk">
                { getTruncatedString(session.formatted.get('working_dir') as string) }
              </span>
              <span className="chunk uppercased">
                <span className="label">created: { session.formatted.get('created') }</span>
              </span>
              { session.r_version &&
                session.workbench === RStudio &&
                (session.formatted.get('last_used') as string)?.length > 0 ? 
                <span className="chunk uppercased">
                  <span className="label">last used: { session.formatted.get('last_used') }</span>
                </span>
                : 
                null
              }
              { session.jobs?.length ? 
                <button 
                  aria-label={ showLauncherSummaryLabel }
                  title={ showLauncherSummaryLabel }
                  aria-controls={ `job-summary-${session.id}` }
                  className={ `dropdown bi ${ summaryExpanded ? 'bi-chevron-up' : 'bi-chevron-down'}` }
                  style={ { position: 'absolute', bottom: 0, right: 0 } }
                  onClick={ noProp(handleOnSummaryExpanded) }
                />
                :
                null
              }
            </div>
            { session.jobs?.length ? 
              <JobSummary 
                session={ session } 
                expanded={ summaryExpanded }
                onSelect={ job => { onInfo(session, job); } }
              />
              :
              null
            }
          </div>
          { [ 'running', 'suspended' ].includes(statusName) ? 
            <div aria-hidden="true" className={ `join-hint ${transitionClass}` }>
              { `(Click to ${statusName === 'suspended' ? 'resume' : 'join'})` }
            </div>
            : 
            null
          }
        </div>
        <div className={ `auto-join-indicator${ showAutoJoinIndicator ? ' visible' : '' }` }>
          <span className="bi-arrow-right-circle-fill"/>
        </div>
        <CSSTransition
          in={ showAutoJoinOverlay }
          appear
          unmountOnExit
          nodeRef={ overlay }
          timeout={ 2000 }
          onEnter={ ()=>{ sizeToContent(overlay); } }
          onEntering={ ()=>sizeFull(overlay) }
          onExiting={ ()=>sizeToContent(overlay) }
          onExited={ ()=>hide(overlay) }
        >
          <div className="session-transition" ref={ overlay }>
            <div className="underlay"/>
            <div className="listItem transition-container" >
              { icon }
              <div className="itemDetails">
                <div className="itemHeader">
                  <span className="itemTitle" title={ nameFormatted }>
                    { getTruncatedString(nameFormatted) }
                  </span>
                </div>
              </div>
            </div>
          </div>
        </CSSTransition>
      </div>
    </div>
  );
}

function categorizeJobs(session: ISession): Map<string, IJob[]> {
  const jobsCategorized = new Map<string, IJob[]>();  

  for (const job of session.jobs) {
    const status = job.status.toLowerCase();
    if (!jobsCategorized.has(status)) {
      jobsCategorized.set(status, [ job ]);
    } else {
      jobsCategorized.get(status)?.push(job);
    }
  }

  return jobsCategorized;
}

function heightZero(node: HTMLElement) {
  node.style.height = '0';
}

function heightAuto(node: HTMLElement) {
  node.style.height = '';
}

function heightContent(node: HTMLElement) {
  const range = new Range();
  range.selectNodeContents(node);
  node.style.height = `${range.getBoundingClientRect().height + 4}px`;
}

function formatCategoryText(status: string, categorizedJobs: ReturnType<typeof categorizeJobs>): string {
  const jobList = categorizedJobs.get(status.toLowerCase());
  if (!jobList) { return ''; }

  return `${jobList.length} ${status}`;
}

// decode Launcher's job IDs to get the platform-native representation.
// see: decodeJobId() in Launcher's Utils.cpp
function decodeJobId(jobId: string): string {
  try {
    return atob(jobId.replace('-', '/')).split(':')[1];
  } catch {
    return jobId; // use the encoded job ID as a fallback
  }
}

interface JobSummaryProps {
  session: ISession
  expanded: boolean
  onSelect: (job: IJob) => void
}

function JobSummary({ session, expanded, onSelect }: JobSummaryProps): JSX.Element {

  const jobsCategorized = categorizeJobs(session);

  const lastRunning = jobsCategorized.get('running')?.at(-1);

  const handleOnSelect = (status: string): () => void => {
    return () => {
      const firstOfStatus = jobsCategorized.get(status)?.[0];
      if (!firstOfStatus) { return; }
      onSelect(firstOfStatus);
    };
  };

  const status: IJobState = lastRunning ? 
    jobStatus(lastRunning) 
    :
    { 
      name: '',
      title: '',
      description: '',
      color: 'var(--grey50)' 
    };

  return (
    <CSSTransition
      in={ expanded }
      timeout={ 300 }
      style={ { height: 0, overflow: 'hidden', transition: 'all 300ms var(--ease-out)' } }
      onEnter={ heightZero }
      onEntering={ heightContent }
      onEntered={ heightAuto }
      onExit={ heightContent }
      onExiting={ heightZero }
    >
      <div 
        id={ `job-summary-${session.id}` }
        role="group"
        className="job-summary"
        aria-hidden={ expanded ? undefined : 'true' }
        aria-label={ `Launcher summary for ${session.formatted.get('display_name') as string}` }
      >
        {
          !lastRunning ?
            null
            :
            <div 
              className="job-summary-details" 
              tabIndex={ expanded ? 0 : -1 }
              style={ { '--status-col': status.color } as React.CSSProperties }
              onClick={ noProp(handleOnSelect('running')) }
              onKeyUp={ keyboardConfirm(handleOnSelect('running')) }
              role="button"
              aria-label="More Info"
            >
              <div className="job-summary-label">Cluster:</div>
              <div className="job-summary-value">{ lastRunning.cluster }</div>
              { /* Show platform-native job IDs for Slurm & Kubernetes. */ }
              { lastRunning.cluster !== 'Local' ?
                <>
                  <div className="job-summary-label">Job&nbsp;ID:</div>
                  <div className="job-summary-value">{ decodeJobId(lastRunning.id) }</div>
                </>
                : null
              }
              { lastRunning.queues.length == 1 ?
                <>
                  <div className="job-summary-label">Queue:</div>
                  <div className="job-summary-value">{ lastRunning.queues[0] }</div>
                </>
                : null
              }
              { lastRunning.host !== '' ?
                <>
                  <div className="job-summary-label">Host:</div>
                  <div className="job-summary-value">{ lastRunning.host }</div>
                </>
                : null
              }
              { lastRunning.container?.image ?
                <>
                  <div className="job-summary-label">Image:</div>
                  <div className="job-summary-value">{ lastRunning.container?.image }</div> 
                </>
                : null
              }
              { session.launch_parameters?.aws_role ?
                <>
                  <div className="job-summary-label">AWS&nbsp;Role:</div>
                  <div className="job-summary-value">{ session.launch_parameters.aws_role }</div>
                </>
                : null
              }
              { session.launch_parameters?.databricks_instance ?
                <>
                  <div className="job-summary-label">Databricks Workspace:</div>
                  <div className="job-summary-value">{ session.launch_parameters.databricks_instance }</div>
                </>
                : null
              }
              { session.launch_parameters?.snowflake_role ?
                <>
                  <div className="job-summary-label">Snowflake&nbsp;Role:</div>
                  <div className="job-summary-value">{ session.launch_parameters.snowflake_role }</div>
                </>
                : null
              }
              { /* Show resource profiles for supported plugins. */ }
              { (lastRunning.cluster !== 'Local' && lastRunning.resourceProfile) ?
                <>
                  <div className="job-summary-label">Resource&nbsp;Profile:</div>
                  <div className="job-summary-value">{ lastRunning.resourceProfile }</div>
                </>
                : null
              }
            </div>
        }
        { Array.from(jobsCategorized.entries()).map(entry => {
          const [ key, value ] = entry;
          if (key === 'running') { return null; }

          const status = jobStatus(value[0]); 
          const text = formatCategoryText(key, jobsCategorized);
          return <div 
            key={ key }
            className="job-summary-details" 
            tabIndex={ expanded ? 0 : -1 }
            onClick={ noProp(handleOnSelect(key)) }
            onKeyUp={ keyboardConfirm(handleOnSelect(key)) }
            role="button"
            aria-label={ text + ': More Info' }
          >
            <div 
              className="status-tag plain" 
              style={ { 
                gridColumn: '1 / span 2',
                '--status-col': status.color
              } as React.CSSProperties }
            >
              { text }
            </div>
          </div>;
        }) }
      </div>
    </CSSTransition>
  );

}
