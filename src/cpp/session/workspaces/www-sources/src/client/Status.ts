/*
 * Status.ts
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

import exp from 'constants';
import { IJob, ISession } from './Interface';
import { SessionExpirationData } from './SessionExpiration';

export type SessionType = 'all' | 'other' | 'r'

export interface ISessionState {
  name: string
  title: string
  type: SessionType
  description: string
  color?: string 
  promptRequired: boolean
  interactionEnabled: boolean
  navigationEnabled: boolean
  decoration?: string
}

export interface IJobState {
  name: string
  title: string
  description: string
  color?: string 
  decoration?: string
}

export function isTransitionState(state: string) {
  return [ 
    'launching',
    'resuming',
    'starting',
    'pending',
    'suspending',
    'shutting_down',
    'destroy_pending',
    'quitting'
  ].includes(state.toLowerCase());
}

/**
 * Computes the sessionStatus based on information within the session itself, as well
 * as the "launcher" and "suspending" flags
 * 
 * @param session - the session object used for status calculation
 */
export function sessionStatus(session: ISession): ISessionState {
  const { activity_state = '' } = session;
  const activityState = activity_state.toLowerCase();

  const result: ISessionState = {
    name: activityState || 'launching',
    title: '',
    type: 'all',
    description: '',
    color: 'var(--grey50)',
    promptRequired: true,
    interactionEnabled: true,
    navigationEnabled: false,
    decoration: ''
  };

  switch (activityState) {
  case 'resume':
  case 'resuming':
    result.type = 'r';
    result.title = 'Resuming';
    result.color = 'var(--gold)';
    result.description = 'The session is currently being resumed. Large sessions could take a while to resume.';
    if (session.formatted?.get('suspend_size')) { 
      const formattedString = String(session.formatted.get('suspend_size'));
      result.title += ` (${formattedString})`; 
    }
    result.interactionEnabled = false;
    break;
  case 'suspend':
  case 'suspending':
  case 'saved':
    result.type = 'r';
    result.name = 'suspending';
    result.color = 'var(--orange-super-pale)';
    result.description = 'The session is currently suspending to disk.';
    result.interactionEnabled = false;
    break;
  case 'shutdown':
  case 'shutting_down':
  case 'destroy_pending':
  case 'ended':
    result.name = 'shutting_down';
    result.title = 'Shutting down';
    result.color = 'var(--red-orange)';
    result.description = 'The session is shutting down.';
    result.interactionEnabled = false;
    break;
  case 'kill':
  case 'quitting':
    result.name = 'quitting';
    result.color = 'var(--red)';
    result.description = 'The session is being forcefully quit.';
    result.interactionEnabled = false;
    break;
  case 'launch':
  case 'launching':
    result.name = 'launching';
    result.color = 'var(--med-blue)';
    result.description = 'The session is starting up';
    result.interactionEnabled = false;
    break;
  case 'starting':
    result.color = 'var(--med-blue)';
    result.description = 'The session is starting up';
    result.interactionEnabled = false;
    break;
  case 'pending':
  {
    let pendingJobWithMessage: IJob | undefined = undefined;
    const pendingJobs = session.jobs?.filter(job => {
      // use the forbidden technique to find the first job with a status message
      if (!pendingJobWithMessage && job.statusMessage) { pendingJobWithMessage = job; }
      return job.status.toLowerCase() === 'pending';  
    }) || [];
    result.color = 'var(--gold)';
    if (!pendingJobWithMessage) {
      const plural = pendingJobs.length > 1 ? 'processes are' : 'process is';
      result.description = `The session is starting up. ${pendingJobs.length} ${plural} in a pending state.`;
    } else {
      pendingJobWithMessage = (pendingJobWithMessage as IJob);
      result.description = `A process in a pending state has returned a diagnostic message:\n"${pendingJobWithMessage.statusMessage}"`;
      result.decoration = `${Date.now() - new Date(pendingJobWithMessage.submissionTime).valueOf() < 7000 ? 'delay ' :''}warn`;
    }
    result.navigationEnabled = true;
    break;
  }
  case 'running':
    if (session.executing) {
      result.type = 'r';
      result.title= 'Executing';
      result.color = 'var(--olive)';
      result.description = 'The session is actively executing R code. The console is busy.';
      // only allow direct link opening of launcher sessions if already active, otherwise we need to prompt
      result.promptRequired = false;
    } else { 
      result.title = 'Active';
      result.color = 'var(--med-blue)';
      result.description = 'The session is running.';
      result.promptRequired = false;
    }
    result.navigationEnabled = true;
    break;
  case 'suspended':
  {
    result.title = 'Suspended';
    result.type = 'r';
    result.color = 'var(--orange-super-pale)';
    result.description = 'The session is suspended to disk.';
    // but if there are any active jobs, then this requires some additional adjustments
    const formattedString = session.formatted?.get('suspend_size') ? String(session.formatted.get('suspend_size')) : '';
    if (formattedString) {
      result.description = result.description.slice(0, -1) + `, occupying ${formattedString}.`;
      result.title += ` (${formattedString})`;
    }
    result.navigationEnabled = true;
    break;
  }
  case 'killed':
  case 'failed':
    result.name = 'failed';
    result.color = 'var(--red-orange)';
    result.description = 'An error has caused this session to fail unexpectedly.';
    result.navigationEnabled = true;
    break;
  case 'canceled':
    result.color = 'var(--red-orange)';
    result.description = 'This session has been canceled ';
    result.navigationEnabled = true;
    break;
  case 'finished':
    result.color = 'var(--olive)';
    result.description = 'All processes are finished for this session.';
    result.navigationEnabled = true;
    break;
  }

  if (!result.title) {
    result.title = result.name[0].toUpperCase() + result.name.slice(1);
  }
  return result;
}

export function actionAllowed(action: string, session: ISession): boolean {
  switch (action) {
  case 'suspend':
    return session.activity_state !== 'suspended';
  case 'resume':
    return session.activity_state !== 'running';
  case 'shutdown':
  case 'kill':
    return ![ 'killed', 'failed', 'canceled', 'finished' ].includes(session.activity_state);
  default:
    return true;
  }
}

export function jobStatus(job: IJob): IJobState {
  const result: IJobState = {
    name: job.status,
    title: '',
    description: '',
    color: 'var(--grey50)'
  };

  switch (job.status.toLowerCase()) {
  case 'canceled':
    result.description = 'The process was canceled by the user before it began to run.';
    result.color = 'var(--red-orange)';
    break;
  case 'failed':
    result.description = `The process could not be launched due to an error. 
    This status does not refer to processes that have exited with a non-zero exit code.`;
    result.color = 'var(--red)';
    break;
  case 'finished':
    result.description  = `Finished executing with exit code ${job.exitCode}.`;
    result.color = 'var(--olive)';
    if (![ 0, 100, 101, 102 ].includes(job.exitCode ?? 0)) {
      result.color = 'var(--gold)';
    }
    break;
  case 'killed':
    result.description = 'The process was forcibly killed while it was running.';
    result.color = 'var(--red-orange)';
    break;
  case 'pending':
    result.description = 'The process was successfully submitted to the scheduling system but has not started running yet.';
    result.color = 'var(--gold)';
    break;
  case 'running':
    result.description = 'The process is currently running.';
    result.color = 'var(--med-blue)';
    break;
  case 'suspended':
    result.description = 'The process was running, but execution was paused and may be resumed at a later time.';
    result.color = '#a89c8a';
    break;
  }

  if (!result.title) { 
    result.title = result.name[0].toUpperCase() + result.name.slice(1);
  }
  return result;
}
