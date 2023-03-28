import {
  IModel,
  IJob, 
  INewSession, 
  ISession,
  ISessionJobResult
} from './Interface';

export interface UserAction {
  sessionName?: string
  sessionId: string 
  name: string
  timestamp: number
}

export class DeleteSessionDirectoryEvent extends Event {
  sessionId: string;
  constructor(sessionId: string) {
    super('delete-directory');
    this.sessionId = sessionId;
  }
}

export class ErrorEvent extends Event {
  error: Error;
  constructor(error: Error) {
    super('error');
    this.error = error;
  }
}

export class GetSessionJobsEvent extends Event {
  jobs: IJob[];
  session: ISession
  constructor(result: ISessionJobResult) {
    super('get-session-jobs');
    this.session = result.session;
    this.jobs = result.jobs;
  }
}

export class SessionOperationEvent extends Event {
  operation: string;
  sessionIds: string[];
  constructor(operation: string, sessionIds: string[]) {
    super('session-operation');
    this.operation = operation;
    this.sessionIds = sessionIds;
  }
}

export class SessionRelabelEvent extends Event {
  sessionId: string;
  label: string;
  constructor(sessionId: string, label: string) {
    super('session-relabel');
    this.sessionId = sessionId;
    this.label = label;
  }
}

export class NewSessionUrlEvent extends Event {
  session: INewSession;
  constructor(session: INewSession) {
    super('session-new-url');
    this.session = session;
  }
}

export class LoadModelEvent extends Event {
  model: IModel;
  constructor(model: IModel) {
  // however, this session will NOT be in the model,
  // so the DisplayModel will not bind any jobs to it.
    super('load-model');
    this.model = model;
  }
}

export class FoundAbnormalExitsEvent extends Event {
  jobs: IJob[] = [];
  constructor(jobs: IJob[]) {
    super('found-abnormal-exits');
    this.jobs = jobs;
  }
}

export class SetLastUserActionsEvent extends Event {
  lastUserActions = new Map<string, UserAction>();
  constructor(lastUserActions: Map<string, UserAction>) {
    super('set-last-user-actions');
    for (const [ key, value ] of lastUserActions.entries()) {
      this.lastUserActions.set(key, value);
    }
  }
}

export class AutoJoinSessionEvent extends Event {
  session: ISession;
  constructor(session: ISession) {
    super('auto-join-session');
    this.session = session;
  }
}

export class SetNewSessionsEvent extends Event {
  newSessions: string[] = [] 
  constructor(readySessions: string[]) {
    super('set-new-sessions');
    this.newSessions = readySessions.slice();
  }
}

export class SetPendingAutoJoinEvent extends Event {
  newSession?: INewSession;
  constructor(session: INewSession | null) {
    super('set-pending-auto-join');
    this.newSession = session || undefined;
  }
}

export class LongStateEvent extends Event {
  session: ISession;
  constructor(session: ISession) {
    super('long-state');
    this.session = session;
  }
}

export class ServerDisconnectEvent extends Event {
  severe: boolean
  constructor(severe = false) {
    super('server-disconnect');
    this.severe = severe;
  }
}

export class ServerReconnectEvent extends Event {
  constructor() { super('server-reconnect'); }
}

