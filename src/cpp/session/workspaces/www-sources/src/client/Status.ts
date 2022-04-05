import { IJob, ISession } from './Interface';

export type SessionType = 'all' | 'other' | 'r'

export interface ISessionState {
  name: string
  type: SessionType
  description: string
  color?: string 
  promptRequired: boolean
  interactionEnabled: boolean
}

export interface IJobState {
  name: string
  description: string
  color?: string 
}

/**
 * Computes the sessionStatus based on information within the session itself, as well
 * as the "launcher" and "suspending" flags
 * 
 * @param session - the session object used for status calculation
 * @param launcher - whether the launcher environment is active
 * @param suspending - whether the session is currently in transition; 
 *   this information comes from another calculation external to the session itself
 *
 */
export function sessionStatus(session: ISession, launcher = false): ISessionState {
  const result: ISessionState = {
    name: '',
    type: 'all',
    description: '',
    color: 'var(--grey50)',
    promptRequired: true,
    interactionEnabled: true
  };


  const isR = session.workbench === 'RStudio';
  const jobStatus = session.job_status.toLowerCase();

  const { lastUserActionTimestamp } = session;
  const lastUserAction = session.lastUserAction?.toLowerCase();
  if (lastUserAction && lastUserActionTimestamp) {
    result.interactionEnabled = false;
    if (lastUserAction === 'launch') {
      result.name = 'Launching';
      result.color = 'var(--med-blue)';
      result.description = 'The session is starting up';
    } else if (lastUserAction === 'suspend') {
      result.name = 'Suspending';
      result.color = '#a89c8a';
      result.description = 'The session is currently suspending to disk.';
    } else if (lastUserAction === 'shutdown') {
      result.name = 'Shutting down';
      result.color = 'var(--red-orange)';
      result.description = 'The session is shutting down.';
    } else if (lastUserAction === 'relabel') {
      result.name = 'Renaming';
      result.color = '#6f4481';
      result.description = 'The session being renamed.';
    } else if (lastUserAction === 'kill') {
      result.name = 'Killing';
      result.color = 'var(--red)';
      result.description = 'The session being killed.';
    }
  } else if (!session.running) {
    const pendingJobs = session.jobs?.filter(job => job.status.toLowerCase() === 'pending') || [];
    if (jobStatus === 'pending' || 
        pendingJobs.length) {
      // Session is not running yet
      result.name = 'Pending';
      result.color = 'var(--gold)';
      const plural = pendingJobs.length > 1 ? 'jobs are' : 'job is';
      result.description = `The session is start up. ${pendingJobs.length} ${plural} in a pending state.`;
    } else if (jobStatus === 'running') {
      // Job is running but session isn't; we are probably either starting up or shutting down
      // (but no way to tell which one from here)
      result.name = 'Preparing';
      result.color = '#7d9060';
      result.description = `A job is running but the session is not.
      This generally means that the session is waiting to complete 
      a task before marking itself as "Running."`;
    } else if (isR) {
      result.name = 'Suspended';
      result.type = 'r';
      result.color = '#a89c8a';
      result.description = 'The session is suspended to disk.';
      if (session.formatted?.get('suspend_size')) { 
        const formattedString = String(session.formatted.get('suspend_size'));
        result.name += ` (${formattedString})`; 
        result.description = result.description.slice(0, -1) + `, occupying ${formattedString}.`;
      }
    } else {
      result.name = 'Halted';
      result.type = 'other';
      result.color = '#a89c8a';
      result.description = 'The session is currently halted.';
    }
  } else {
    if (launcher && (jobStatus === 'finished' || !session.jobs?.length)) {
      result.name = 'Killed';
      result.color = 'var(--red-orange)';
      result.description = `In launcher mode, a running session should always have a running job.
      If it does not, then something is out of sync as the underlying 
      job was most likely "killed" by another source.`;
    } else if (isR) {
      result.type = 'r';
      if (session.executing) {
        result.name = 'Executing';
        result.color = 'var(--olive)';
        result.description = 'The session is actively executing R code. The console is busy.';
        // only allow direct link opening of launcher sessions if already active, otherwise we need to prompt
        result.promptRequired = false;
      } else {
        result.name = 'Idle';
        result.color = 'var(--med-blue)';
        result.description = 'The session is running in idle. The console is not busy.';
        result.promptRequired = false;
      }
    } else {
      // "executing" is not set on non-r type sessions
      result.type = 'other';
      result.name = 'Active';
      result.color = 'var(--med-blue)';
      result.description = 'The session is running.';
      result.promptRequired = false;
    }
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
    result.description  = `The job was launched and finished executing.
    This includes jobs where the process exited with a non-zero exit code.`;
    result.color = 'var(--olive)';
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
