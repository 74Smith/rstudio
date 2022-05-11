/*
 * Session.tsx
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { IJob, ISession } from './client/Interface';
import React, { useEffect, useState } from 'react';

import HomepageClient, { 
  SetLastUserActionsEvent,
  SetNewSessionsEvent,
  UserAction 
} from './client/HomepageClient';
import { getTruncatedString } from './utils';
import { sessionStatus, jobStatus, IJobState } from './client/Status';
import StatusIndicator from './StatusIndicator';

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

  const [ lastUserAction, setLastUserAction ] = useState(propLastUserAction);
  const [ newSession, setNewSession ] = useState(remote.getNewSessions().includes(propSession.id));
  const [ session, setSession ] = useState(propSession);
  const [ status, setStatus ] = useState(sessionStatus(propSession));
  const [ summaryExpanded, setSummaryExpanded ] = useState(false);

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

    const onSetLastUserAction = (evt: Event) => {
      const lastUserAction = (evt as SetLastUserActionsEvent).lastUserActions.get(propSession.id);
      setLastUserAction(lastUserAction);
    };

    const onSetNewSessions = (evt: Event) => {
      const newSessions = (evt as SetNewSessionsEvent).newSessions;
      setNewSession(newSessions.includes(propSession.id));
    };

    remote.addEventListener('set-last-user-actions', onSetLastUserAction);
    remote.addEventListener('set-new-sessions', onSetNewSessions);

    return (() => {
      remote.removeEventListener('set-last-user-actions', onSetLastUserAction);
      remote.removeEventListener('set-new-sessions', onSetNewSessions);
    });
  }, [ remote, propSession ]);


  const handleOnSuspend = noProp(() => {
    onSuspend(propSession);
  });

  const handleOnNavigate = noProp((e: React.MouseEvent<HTMLElement>) => {
    if (status.interactionEnabled && e.button !== 1) {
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

  let iconType = 'rstudio';
  if (session.workbench?.toLowerCase().includes('jupyter')) {
    iconType = 'jupyterNotebook';
  } else if (session.workbench?.toLowerCase().includes('vs')) {
    iconType = 'vsCode';
  }

  const iconClass = 'itemImage ' + iconType;

  const statusName = status.name.toLowerCase();

  const transitionClass = status.interactionEnabled ? '' : 'transitioning';
  const suspendResumeButton = session.workbench === 'RStudio' && [ 'running', 'suspended' ].includes(statusName) ?
    <button
      aria-label={ 'Suspend ' + nameFormatted }
      className={ `action ${transitionClass}` }
      onClick={ statusName === 'running' ? handleOnSuspend : handleOnNavigate }
      style={ { padding: '0px' } }
    >
      <span className={ `infoIcon ${ statusName === 'running' ? 'bi-pause-circle' : 'bi-play-circle'}` }></span>
      <span className="actionTitle">{ statusName === 'running' ? 'Suspend' : 'Resume' }</span>
    </button>
    : 
    null;


  const sessionLink =
    <span className="itemTitle" title={ nameFormatted }>
      { getTruncatedString(nameFormatted) }
    </span>;

  return (
    <div role="listitem" aria-label={ nameFormatted }>
      <div 
        className={ `listItem navigable${newSession ? ' new-session' : ''}` }
        onClick={ handleOnNavigate } 
        onMouseUp={ onMouseUp }
      >
        <div className={ iconClass } />
        <div className="itemDetails">
          <div className="itemHeader">
            <a 
              className={ transitionClass }
              rstudio-session-link={ session.url }
              href={ session.url } 
              rel="noreferrer" 
              target="_blank"
              onClick={ e => { e.preventDefault(); } }
            >{ sessionLink }</a>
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
              { session.workbench === 'RStudio' && (
                <button
                  aria-label={ 'Rename ' + nameFormatted }
                  className={ `action ${transitionClass}` }
                  onClick={ handleOnRelabel }
                  style={ { padding: '0px' } }
                >
                  <span className="infoIcon bi-pencil" />
                  <span className="actionTitle"> Rename</span>
                </button>
              ) }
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
              { session.r_version &&
                iconType !== 'jupyterNotebook' &&
                iconType !== 'vsCode' ?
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
              {
                session.r_version &&
                iconType !== 'jupyterNotebook' &&
                iconType !== 'vsCode' &&
                (session.formatted.get('last_used') as string)?.length > 0 ? 
                  <span className="chunk uppercased">
                    <span className="label">last used: { session.formatted.get('last_used') }</span>
                  </span>
                  : 
                  null
              }
              { session.jobs?.length ? 
                <button 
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
            <div className={ `join-hint ${transitionClass}` }>
              { `(Click to ${statusName === 'suspended' ? 'resume' : 'join'})` }
            </div>
            : 
            null
          }
        </div>
      </div>
    </div>
  );
}

interface JobSummaryProps {
  session: ISession
  expanded: boolean
  onSelect: (job: IJob) => void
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

function JobSummary({ session, expanded, onSelect }: JobSummaryProps): JSX.Element {

  const jobsCategorized = categorizeJobs(session);

  const lastRunning = jobsCategorized.get('running')?.at(-1);

  const handleOnSelect = (status: string): (e: React.MouseEvent<HTMLDivElement>) => void => {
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
      <div className="job-summary">
        {
          !lastRunning ?
            null
            :
            <div 
              className="job-summary-details" 
              style={ { '--status-col': status.color } as React.CSSProperties }
              onClick={ noProp(handleOnSelect('running')) }
            >
              <div 
                className="status-tag plain" 
                style={ { 
                  gridColumn: '1 / span 2',
                  '--status-col': status.color 
                } as React.CSSProperties }
              >
                { `Active ${lastRunning.cluster ? 'on ' + lastRunning.cluster.toUpperCase() : ''}` }
              </div>
              <div className="job-summary-label">NAME</div> 
              <div className="job-summary-value">{ lastRunning.name }</div> 
              <div className="job-summary-label">CLUSTER</div> 
              <div className="job-summary-value">{ lastRunning.cluster }</div> 
              <div className="job-summary-label">IMAGE</div> 
              <div className="job-summary-value">{ lastRunning.container?.image }</div> 
            </div>
        }
        { Array.from(jobsCategorized.entries()).map(entry => {
          const [ key, value ] = entry;
          if (key === 'running') { return null; }

          const status = jobStatus(value[0]); 
          return <div 
            key={ key }
            className="job-summary-details" 
            onClick={ noProp(handleOnSelect(key)) }
          >
            <div 
              className="status-tag plain" 
              style={ { 
                gridColumn: '1 / span 2',
                '--status-col': status.color
              } as React.CSSProperties }
            >
              { formatCategoryText(key, jobsCategorized) }
            </div>
          </div>;
        }) }
      </div>
    </CSSTransition>
  );

}
