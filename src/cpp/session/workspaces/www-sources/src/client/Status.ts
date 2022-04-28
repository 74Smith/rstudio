import { IJob, ISession } from './Interface';

export type SessionType = 'all' | 'other' | 'r'

export interface ISessionState {
  name: string
  type: SessionType
  description: string
  color?: string 
  promptRequired: boolean
  interactionEnabled: boolean
  decoration?: string
}

export interface IJobState {
  name: string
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
  const result: ISessionState = {
    name: '',
    type: 'all',
    description: '',
    color: 'var(--grey50)',
    promptRequired: true,
    interactionEnabled: true,
    decoration: ''
  };

  const { activity_state = 'launching' } = session;
  const activityState = activity_state.toLowerCase();
  switch (activityState) {
  case 'resume':
  case 'resuming':
    result.type = 'r';
    result.name = 'Resuming';
    result.color = 'var(--gold)';
    result.description = 'The session is currently being resumed. Large sessions could take a while to resume.';
    if (session.formatted?.get('suspend_size')) { 
      const formattedString = String(session.formatted.get('suspend_size'));
      result.name += ` (${formattedString})`; 
    }
    result.interactionEnabled = false;
    break;
  case 'suspend':
  case 'suspending':
    result.type = 'r';
    result.name = 'Suspending';
    result.color = 'var(--orange-super-pale)';
    result.description = 'The session is currently suspending to disk.';
    result.interactionEnabled = false;
    break;
  case 'shutdown':
  case 'shutting_down':
    result.name = 'Shutting down';
    result.color = 'var(--red-orange)';
    result.description = 'The session is shutting down.';
    result.interactionEnabled = false;
    break;
  case 'kill':
  case 'quitting':
    result.name = 'Quitting';
    result.color = 'var(--red)';
    result.description = 'The session being forcefully quit.';
    result.interactionEnabled = false;
    break;
  case 'launch':
  case 'launching':
    result.name = 'Launching';
    result.color = 'var(--med-blue)';
    result.description = 'The session is starting up';
    result.interactionEnabled = false;
    break;
  case 'starting':
    result.name = 'Starting';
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
    result.name = 'Pending';
    result.color = 'var(--gold)';
    if (!pendingJobWithMessage) {
      const plural = pendingJobs.length > 1 ? 'jobs are' : 'job is';
      result.description = `The session is starting up. ${pendingJobs.length} ${plural} in a pending state.`;
    } else {
      pendingJobWithMessage = (pendingJobWithMessage as IJob);
      result.description = `A job in a pending state has returned a diagnostic message:\n"${pendingJobWithMessage.statusMessage}"`;
      result.decoration = `${Date.now() - new Date(pendingJobWithMessage.submissionTime).valueOf() < 7000 ? 'delay ' :''}warn`;
    }
    break;
  }
  case 'running':
    if (session.executing) {
      result.type = 'r';
      result.name = 'Executing';
      result.color = 'var(--olive)';
      result.description = 'The session is actively executing R code. The console is busy.';
      // only allow direct link opening of launcher sessions if already active, otherwise we need to prompt
      result.promptRequired = false;
    } else { 
      result.name = 'Active';
      result.color = 'var(--med-blue)';
      result.description = 'The session is running.';
      result.promptRequired = false;
    }
    break;
  case 'suspended':
  {
    result.name = 'Suspended';
    result.type = 'r';
    result.color = 'var(--orange-super-pale)';
    result.description = 'The session is suspended to disk.';
    // but if there are any active jobs, then this requires some additional adjustments
    const activeJobs = session.jobs?.filter(job => job.status.toLowerCase() === 'running') || [];
    const formattedString = session.formatted?.get('suspend_size') ? String(session.formatted.get('suspend_size')) : '';
    if (activeJobs.length) {
      result.interactionEnabled = false;
      result.name = 'Suspending';
      result.description = `An active execution is still shutting down. The session will occupy ${formattedString} on disk when suspended.`;
    } else if (formattedString) {
      result.description = result.description.slice(0, -1) + `, occupying ${formattedString}.`;
    }

    if (formattedString) { result.name += ` (${formattedString})`; }

    break;
  }
  case 'killed':
  case 'failed':
    result.name = 'Failed';
    result.color = 'var(--red-orange)';
    result.description = 'An error has caused this session to fail unexpectedly.';
    break;
  case 'canceled':
    result.name = 'Canceled';
    result.color = 'var(--red-orange)';
    result.description = 'This session has been canceled ';
    break;
  case 'finished':
    result.name = 'Finished';
    result.color = 'var(--olive)';
    result.description = 'All jobs are finished on this session.';
    break;
  }

  return result;
}

export function jobStatus(job: IJob): IJobState {
  const result: IJobState = {
    name: job.status,
    description: '',
    color: 'var(--grey50)'
  };

  switch (job.status.toLowerCase()) {
  case 'canceled':
    result.description = 'The job was canceled by the user before it began to run.';
    result.color = 'var(--red-orange)';
    break;
  case 'failed':
    result.description = `The job could not be launched due to an error. 
    This status does not refer to jobs where the process exited with a non-zero exit code.`;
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
    result.description = 'The job was forcibly killed while it was running.';
    result.color = 'var(--red-orange)';
    break;
  case 'pending':
    result.description = 'The job was successfully submitted to the job scheduling system but has not started running yet.';
    result.color = 'var(--gold)';
    break;
  case 'running':
    result.description = 'The job is currently running.';
    result.color = 'var(--med-blue)';
    break;
  case 'suspended':
    result.description = 'The job was running, but execution was paused and may be resumed at a later time.';
    result.color = '#a89c8a';
    break;
  }

  return result;
}
