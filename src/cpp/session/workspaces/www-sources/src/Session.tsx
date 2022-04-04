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

import Model, { SetLastUserActionsEvent, UserAction } from './client/Model';
import { getTruncatedString } from './utils';
import { sessionStatus } from './client/Status';
import StatusIndicator from './StatusIndicator';

import './Session.css';

interface ISessionProps {
   launcher: boolean;
   onQuit: (session: ISession) => void;
   onNavigate: (session: ISession, newTab?: boolean) => void;
   onSuspend: (session: ISession) => void;
   onRelabel: (session: ISession) => void;
   onInfo: (session: ISession, job?: IJob) => void;
   remote: Model;
   session: ISession;
   lastUserAction?: UserAction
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
  const [ session, setSession ] = useState(propSession);
  const [ status, setStatus ] = useState(sessionStatus(propSession, launcher));
  const [ summaryExpanded, setSummaryExpanded ] = useState(false);

  useEffect(() => {
    const session = { ...propSession };
    if (lastUserAction) {
      session.lastUserAction = lastUserAction.name;
      session.lastUserActionTimestamp = lastUserAction.timestamp;
    }

    setStatus(sessionStatus(session, launcher));
    setSession(session);

  }, [ propSession, lastUserAction, launcher ]);

  useEffect(() => {

    const onSetLastUserAction = (evt: Event) => {
      const lastUserAction = (evt as SetLastUserActionsEvent).lastUserActions.get(propSession.id);
      setLastUserAction(lastUserAction);
    };

    remote.addEventListener('set-last-user-actions', onSetLastUserAction);

    return (() => {
      remote.removeEventListener('set-last-user-actions', onSetLastUserAction);
    });
  }, [ remote, propSession ]);


  const handleOnSuspend = (e: React.MouseEvent<HTMLButtonElement>) => {
    e.stopPropagation();
    onSuspend(propSession);
  };

  const handleOnNavigate = (e: React.MouseEvent<HTMLDivElement>) => {
    e.stopPropagation();
    onNavigate(propSession); 
  };

  const handleOnShowInfo = (e: React.MouseEvent<HTMLButtonElement>) => {
    e.stopPropagation();
    onInfo(propSession); 
  };

  const handleOnRelabel = (e: React.MouseEvent<HTMLButtonElement>) => {
    e.stopPropagation();
    onRelabel(propSession); 
  };

  const handleOnQuit = (e: React.MouseEvent<HTMLButtonElement>) => {
    e.stopPropagation();
    onQuit(propSession); 
  };

  const handleOnSummaryExpanded = (e: React.MouseEvent<HTMLButtonElement>) => {
    e.stopPropagation();
    setSummaryExpanded(!summaryExpanded);
  };

  const nameFormatted = session.formatted.get('display_name') as string;

  const suspendResumeButton = !!session.workbench &&
    session.running &&
    status.name !== 'Killed' &&
    session.workbench === 'RStudio' ?
    <button
      aria-label={ 'Suspend ' + nameFormatted }
      className="action"
      onClick={ handleOnSuspend }
      style={ { padding: '0px' } }
    >
      <span className="infoIcon bi-pause-circle"></span>
      <span className="actionTitle">Suspend</span>
    </button>
    : 
    null;

  let iconType = 'rstudio';
  if (!!session.workbench && session.workbench.toLowerCase().indexOf('jupyter') !== -1) {
    iconType = 'jupyterNotebook';
  } else if (!!session.workbench && session.workbench.toLowerCase().indexOf('vs') !== -1) {
    iconType = 'vsCode';
  }

  const iconClass = 'itemImage ' + iconType;

  const transitionClass = status.interactionEnabled ? '' : 'transitioning';

  return (
    <div role="listitem" aria-label={ nameFormatted } className={ transitionClass }>
      <div className="listItem navigable" onClick={ handleOnNavigate }>
        <div className={ iconClass } />
        <div className="itemDetails">
          <div className="itemHeader">
            <span className="itemTitle" title={ nameFormatted }> { getTruncatedString(nameFormatted) } </span>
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
                  className="action"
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
          <div className="itemMeta">
            <div className="itemInfo">
              <StatusIndicator status={ status }/>
              { !!session.r_version &&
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
                !!session.r_version &&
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
                  onClick={ handleOnSummaryExpanded }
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

function JobSummary({ session, expanded, onSelect }: JobSummaryProps): JSX.Element {

  const jobsCategorized = categorizeJobs(session);

  const formatCategoryText = (status: string, categorizedJobs: ReturnType<typeof categorizeJobs>): string => {
    const jobList = categorizedJobs.get(status.toLowerCase());
    if (!jobList) { return ''; }

    return `${jobList.length} job${jobList.length > 1 ? 's' : ''} ${status}`;
  };

  const lastRunning = jobsCategorized.get('running')?.at(-1);

  const handleOnSelect = (status: string): (e: React.MouseEvent<HTMLDivElement>) => void => {
    return (e: React.MouseEvent<HTMLDivElement>) => {
      e.stopPropagation();
      const firstOfStatus = jobsCategorized.get(status)?.[0];
      if (!firstOfStatus) { return; }
      onSelect(firstOfStatus);
    };
  };

  return (
    <div className="job-summary" style={ { display: expanded ? 'block' : 'none' } } >
      {
        !lastRunning ?
          null
          :
          <div className="job-summary-details" onClick={ handleOnSelect('running') }>
            <>
              <div style={ { gridColumn: '1 / span 2' } }>
                { formatCategoryText('running', jobsCategorized) }
              </div>
              <div className="job-summary-label">NAME</div> 
              <div className="job-summary-value">{ lastRunning.name }</div> 
              <div className="job-summary-label">CLUSTER</div> 
              <div className="job-summary-value">{ lastRunning.cluster }</div> 
              <div className="job-summary-label">IMAGE</div> 
              <div className="job-summary-value">{ lastRunning.container?.image }</div> 
            </>
          </div>
      }
      { Array.from(jobsCategorized.keys()).map(key => {
        if (key === 'running') { return null; }
        return <div 
          key={ key }
          className="job-summary-details" 
          onClick={ handleOnSelect(key) }
        >
          <div style={ { gridColumn: '1 / span 2' } }>
            { formatCategoryText(key, jobsCategorized) }
          </div>
        </div>;
      }) }
    </div>
  );

}
