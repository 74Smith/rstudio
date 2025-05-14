/*
 * HomepageClient.ts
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

import {
  IJob,
  IJobOutput,
  IJobResourceUtilization,
  IAuditDetailsResult,
  IJobResult,
  IAuditedJobResult,
  IAuditedJobsResult,
  IJobStatusUpdate,
  ILaunchError,
  IModel,
  INewSession,
  INewSessionRequest,
  ISession,
  ISessionJobResult,
  ISessionPrimitive,
  JSONPrimitive
} from './Interface';

import DisplayModel from './DisplayModel';
import HttpStream from './HttpStream';
import { handle401, navigate } from './Navigation';
import { 
  AUTO_JOIN_SHOW,
  AUTO_JOIN_TRAN_DELAY,
  USER_ACTION_STALE
} from './Timing';
import { RStudio, JupyterLab, JupyterNotebook, VSCode, Positron } from './Workbenches';
import { actionAllowed } from './Status';
import { UserAction } from './Events';
import rstudioLogo from '../images/logoRStudioIcon.svg';
import jupyterLabLogo from '../images/jupyterLab.svg';
import jupyterNotebookLogo from '../images/jupyterNotebook.svg';
import vsCodeLogo from '../images/vsCode.svg';
import positronLogo from '../images/positron.svg';
import { Evt } from './evt';
import { LaunchSpec } from 'launcher/LauncherModel';
import { SessionExpiration } from './SessionExpiration';
import Formatter from './Formatter';
export interface FavoriteWorkbenches {
  [wbName: string]: number | undefined
  [RStudio]?: number
  [JupyterLab]?: number 
  [JupyterNotebook]?: number
  [VSCode]?: number
  [Positron]?: number
}

const NEW_SESSIONS = 'new-sessions';
const CLEAR_VSCODE_DB_ON_LOGOUT = 'clear-vscode-db-on-logout';
const CLEAR_POSITRON_DB_ON_LOGOUT = 'clear-positron-db-on-logout';
const ABNORMAL_EXITS = 'abnormal-exits';
const AUTO_JOIN = 'auto-join';
const FAVORITE_WORKBENCHES = 'favorite-workbenches';
const NOTIFY_BY_DEFAULT = 'notify-by-default';

const MIN_STATUS_STREAM_MILLIS = 5000;

function isSessionDifferent(previousState?: ISessionPrimitive, currentState?: ISessionPrimitive): boolean {

  if ((!previousState && currentState) || (previousState && !currentState)) { return true; }
  
  let result = previousState?.activity_state !== currentState?.activity_state;

  if (currentState?.display_name) {
    result = result || previousState?.display_name !== currentState.display_name;
  }

  if (currentState?.label) {
    result = result || previousState?.label !== currentState.label;
  }

  if (!result && previousState && currentState) {
    // jupyter and vscode sessions don't have 'executing'
    if (typeof currentState.executing !== 'undefined' &&
        typeof previousState.executing !== 'undefined') {
      result = previousState.executing !== currentState.executing;
    }
  }

  return result;
}

function isJobDifferent(previousState?: IJob, currentState?: IJob): boolean {

  if ((!previousState && currentState) || (previousState && !currentState)) { return true; }
  
  const result = previousState?.statusMessage !== currentState?.statusMessage ||
                 previousState?.status !== currentState?.status;

  return result;
}

function isCompletedStatus(jobStatus: string) {
  const status = jobStatus.toLowerCase();
  return status === 'finished' || status === 'failed' || status === 'killed' || status === 'canceled';
}

function hasAnActiveJob(jobs: IJob[]): boolean {
  if (jobs?.length) {
    for (const job of jobs) {
      if (!isCompletedStatus(job.status))
        return true;
    }
  }
  return false;

}

interface HomepageClientEvents {
  'error': (error: Error) => void
  'new-url': (result: INewSession | null) => void
  'set-workbench': (workbench: string) => void
  'rename-session': (sessionId: string, name: string) => void
  'set-user-actions': (actions: Map<string, UserAction>) => void
  'set-new-sessions': (sessionIds: string[]) => void
  'session-operation': (op: string, sessionIds: string[]) => void
  'get-session-jobs': (session: ISession, jobs: IJob[]) => void
  'set-pending-auto-join': (session: INewSession | null) => void
  'load-model': (model: IModel) => void
  'auto-join-session': (session: ISession) => void
  'server-disconnect': (severe: boolean) => void
  'server-reconnect': () => void
  'abnormal-exits': (jobs: IJob[]) => void
  'delete-session-directory': (sessionId: string) => void
  'set-auto-join': (autoJoin: boolean) => void
  'set-notify': (notify: boolean) => void
}


interface StreamData {
  id: string;
  audited: boolean;
  method: string;
}

/**
 * The Model stores the data model that drives the components (the DisplayModel), and manages most
 * of the server communication and synchronization to the model.
 */
export default class HomepageClient extends Evt<HomepageClientEvents> {
  private static formatter = new Formatter();

  private timestamp: number;
  private activeUpdate: XMLHttpRequest | null;
  private statusStream: HttpStream<IJobStatusUpdate> | null;
  private statusStreamTimer = 0;
  private hasActiveJobs = false;
  private newSessionLaunch = false;

  private completedAuditedJobs: IJob[] = [];

  private lastStatusStreamStart = 0;
  private statusStreamScheduled = false;
  protected displayModel: DisplayModel | null;
  protected callback: ((model: DisplayModel, updatedSessions: string[]) => void) | null;
  private pendingAutoJoin: INewSession | null;
  private forceNav = false;
  private csrfToken?: string;
  protected urlPrefix = '';

  // When an op like suspend session is in progress, disable model updates to avoid using a stale model response
  private inProgressOp = false;

  protected haltPolling = false;

  protected statusChangePending = false;

  // store last-loaded job id list as a string for comparison between loads
  protected abnormalJobIds: string[] = JSON.parse(window.localStorage.getItem(ABNORMAL_EXITS) || '[]') as string[];
  
  // instant feedback for session state updates
  protected lastUserActions = new Map<string, UserAction>();

  // maintain a list of sessions that have been created but not opened
  protected newSessions: string[] = JSON.parse(window.localStorage.getItem(NEW_SESSIONS) || '[]') as string[];

  // recall the local user setting for auto-join. Defaults to "true"
  // we can use logical OR here because getItem returns a string. The string "false" isn't a falsy condition
  protected autoJoin: boolean = JSON.parse(window.localStorage.getItem(AUTO_JOIN) || 'true') as boolean;
  private autoJoinTimer = -1;

  // Recall notification settings.
  protected notifyByDefault: boolean = JSON.parse(window.localStorage.getItem(NOTIFY_BY_DEFAULT) || 'false') as boolean;
  protected sessionsNeedingNotifications = new Set();

  // For job details page - the output for the session
  private jobOutputStreamData: StreamData | null = null;
  private jobOutputStream: HttpStream<IJobOutput> | null = null;
  private jobOutputStreamCallback: ((update: IJobOutput) => void) | null = null;
  private jobOutputStreamCloseCallback: (() => void) | null = null;
  private lastJobOutputStreamStart = 0;
  private jobOutputStreamScheduled = false;
  private jobOutputStreamTimer = -1;

  // For job details page - a status stream request for the specific job
  private jobStatusStreamData: StreamData | null = null;
  private jobStatusStream: HttpStream<IJobStatusUpdate> | null = null;
  private jobStatusStreamCallback: ((update: IJobStatusUpdate) => void) | null = null;
  private lastJobStatusStreamStart = 0;
  private jobStatusStreamScheduled = false;
  private jobStatusStreamTimer = -1;

  private jobResourceStreamData: StreamData | null = null;
  private jobResourceStream: HttpStream<IJobResourceUtilization> | null = null;
  private jobResourceStreamCallback: ((update: IJobResourceUtilization) => void) | null = null;
  private lastJobResourceStreamStart = 0;
  private jobResourceStreamScheduled = false;
  private jobResourceStreamTimer = -1;

  private retryCount = 0;
  private retryTimer = -1;
  protected retryIntervals = [ 2, 2, 2, 2, 5, 5, 10, 20, 30 ];

  // browser options set by server
  protected clearVSCodeDbOnLogout = true;
  protected clearPositronDbOnLogout = true;

  protected favoriteWorkbenches: FavoriteWorkbenches = JSON.parse(window.localStorage.getItem(FAVORITE_WORKBENCHES) || '{}') as FavoriteWorkbenches;

  // The server homepage is displayed at "<root>/s/sessionid/workspaces/"; we need to go up three
  // levels to reach the <root>. Note that we can't just request methods at "/" since the server
  // <root> URL may be behind a reverse-proxied path, such that the ultimate RPC url path is
  // something like:
  // https://servername/rstudio/job_launcher_rpc.
  protected rpcUrlPrefix = '../../../';
  public onError = (error: string) => {
    console.warn(error);
  };

  sessionExpiration: SessionExpiration;

  constructor(urlPrefix?: string, csrfToken?: string, rpcUrlPrefix?: string) {
    super();
    this.timestamp = 0;
    this.activeUpdate = null;
    this.statusStream = null;
    this.callback = null;
    this.pendingAutoJoin = null;
    this.displayModel = null;
    // Set after receiving a status change event, until a model change is detected
    this.statusChangePending = false;

    // Ascertain and store the browser's hidden page API names
    // this is supported on our supported browsers without requiring vendor prefixes

    // Register for page visibility changes if we've got them

    // Handle page visibility change
    document.addEventListener(
      'visibilitychange',
      () => {
        if (this.pageIsHidden() && !this.hasPendingNotifications()) {
          this.cancelActiveUpdate();
          this.cancelStatusStream();
          this.cancelJobStreams();
        } else {
          // Don't poll for the job details page when the callback is not set
          if (this.callback !== null) {
            this.startStatusStream();
            this.poll(this.timestamp, true);
          }
          this.restartJobStreams();
        }
      },
      false
    );

    if (urlPrefix) {
      this.urlPrefix = urlPrefix.replace(/\/$/, '') + '/';
    }

    if (rpcUrlPrefix) {
      this.rpcUrlPrefix = rpcUrlPrefix.replace(/\/$/, '') + '/';
    }

    if (csrfToken) {
      this.csrfToken = csrfToken;
    } else {
      // Read the CSRF token from the document head
      const token = document.querySelector('meta[name="rs-csrf-token"]')?.getAttribute('content');
      if (token) { this.csrfToken = token; }
    }

    this.sessionExpiration = new SessionExpiration(this.csrfToken || '', this.urlPrefix);

    this.disconnectRetry = this.disconnectRetry.bind(this);

  }

  protected openDatabase(dbName: string, storeNames: string[]): Promise<IDBDatabase> {
    return new Promise((resolve, reject) => {
      const dbRequest = indexedDB.open(dbName);
      dbRequest.onerror = () => {
        reject(`Could not open indexedDB ${dbName}.`);
      };
      dbRequest.onupgradeneeded = () => {
        for (const store of storeNames) {
          dbRequest.result.createObjectStore(store);
        }
      };
      dbRequest.onsuccess = () => {
        resolve(dbRequest.result);
      };
    });
  }

  protected insertDataIntoStore(db: IDBDatabase, storeName: string, storeContents: string): Promise<void> {
    return new Promise((resolve, reject) => {
      try {
        const tx: IDBTransaction = db.transaction(storeName, 'readwrite');
        const store: IDBObjectStore = tx.objectStore(storeName);
        const contents = JSON.parse(storeContents);
        for (const key of Object.keys(contents)) {
          const value = JSON.parse(contents[key]);
          store.add(value, key);
        }
        tx.oncomplete = () => {
          resolve();
        };
      } catch (error) {
        console.error('Error inserting data into store:', error);
        reject(error);
      }
    });
  }

  protected async populateDatabases(dbResult: { [key: string]: string }) {
    try {
      const dbPromises = Object.entries(dbResult).map(([ dbName, dbContents ]) => {
        const storeNames = Object.keys(JSON.parse(dbContents));
        return this.openDatabase(dbName, storeNames);
      });
      const databases = await Promise.all(dbPromises);
      try {
        const processingPromises = databases.map(async db => {
          const stores = JSON.parse(dbResult[db.name]);
          try {
            const storePromises = Object.entries(stores).map(([ storeName, storeContents ]) => {
              if (typeof storeContents !== 'string') { return Promise.resolve(); }
              return this.insertDataIntoStore(db, storeName, storeContents);
            });
            await Promise.all(storePromises);
          } catch (error) {
            console.error(`Error processing database ${db}:`, error);
          } finally {
            db.close();
          }
        });
        return Promise.all(processingPromises);
      } catch (error) {
        console.error('Error processing databases:', error);
        throw error;
      }
    } catch (error) {
      console.error('Error opening databases:', error);
      throw error;
    }
  }

  /**
   * Sends a request to rserver to get the VS Code state and loads the response into the IndexedDBs.
   */
  public loadVSCodeState() : Promise<void> {
    if (localStorage.getItem('vscodeDataLoaded') === 'true' || !this.clearVSCodeDbOnLogout) {
      return Promise.resolve();
    }
    return fetch(`${this.urlPrefix}load_vscode_state`, {
      method: 'GET',
      headers: {
        'Content-Type': 'application/json; charset=utf-8'
      }
    }).then(response => {
      handle401(response);

      return response.json();
    }).then(jsonResult => {
      if (jsonResult.result === undefined || jsonResult.result === '{}') { return; }
      return this.populateDatabases(jsonResult.result);
    }).then(() => {
      localStorage.setItem('vscodeDataLoaded', 'true');
      return Promise.resolve();
    }).catch(error => {
      console.error('Error loading VS Code state:', error);
      throw error;
    });
  }

  public loadPositronState() : Promise<void> {
    if (localStorage.getItem('positronDataLoaded') === 'true' || !this.clearPositronDbOnLogout) {
      return Promise.resolve();
    }
    return fetch(`${this.urlPrefix}load_positron_state`, {
      method: 'GET',
      headers: {
        'Content-Type': 'application/json; charset=utf-8'
      }
    }).then(response => {
      handle401(response);
      return response.json();
    }).then(jsonResult => {
      if (jsonResult.result === undefined || jsonResult.result === '{}') { return; }
      return this.populateDatabases(jsonResult.result);
    }).then(() => {
      localStorage.setItem('positronDataLoaded', 'true');
      return Promise.resolve();
    }).catch(error => {
      console.error('Error loading Positron state:', error);
      throw error;
    });
  }

  /**
   * Allocates a new session URL. Note that this doesn't actually start the session; it just
   * creates an ID for it so it's URL-addressable. We do this as a precursor to actually launching
   * it when launches are done explicitly using the job launcher.
   */
  public newSessionUrl(
    req: INewSessionRequest,
    onSuccess: (newSession: INewSession) => void,
    onFailure?: (error: string) => void
  ): Promise<INewSession> {
    return new Promise((resolve, reject) => {
      const xhr = new XMLHttpRequest();
      xhr.open('POST', `${this.urlPrefix}new_session_url`);
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = () => {
        handle401(xhr);

        let result: INewSession | null = null;
        try {
          result = JSON.parse(xhr.responseText);
        } catch (e) {
          const message = 'Could not create new session: unable to parse \'' + xhr.responseText + '\'';
          onFailure?.(message);
          reject(message);
          this.fire('error', new Error(message));
          return;
        }

        if (result !== null) {
          if (typeof result.url === 'undefined') {
            const message = 'Could not create new session: ' + xhr.responseText;
            onFailure?.(message);
            reject(message);
            this.fire('error', new Error(message));
            return;
          }

          if (!result.when) { result.when = Date.now(); }
          onSuccess(result);
          resolve(result);
          this.fire('new-url', result);
        }
      };
      xhr.onerror = () => {
        handle401(xhr);

        if (xhr.statusText !== 'abort') {
          const message = 'Error creating new session: ' + xhr.statusText;
          onFailure?.(message);
          reject(message);
          this.fire('error', new Error(message));
        }
      };
      this.sendRequest(xhr, JSON.stringify(req));
    });
  }

  /**
   * Alter a session (rename, etc.).
   */
  public relabelSession(
    sessionId: string,
    label: string,
    onSuccess: () => void,
    onError: (error: string) => void
  ) {
    const xhr = new XMLHttpRequest();
    xhr.open('post', `${this.urlPrefix}set_session_label?sessionId=` + sessionId);
    xhr.setRequestHeader('Content-Type', 'application/json');
    xhr.onload = () => {
      handle401(xhr);

      onSuccess();

      this.fire('rename-session', sessionId, label);
      this.reloadModelNow();
    };
    xhr.onerror = () => {
      handle401(xhr);

      if (xhr.statusText !== 'abort') {
        let err = 'Error setting session name.';
        err += '\n' + xhr.responseText;

        onError(err);
        this.fire('error', new Error(err));
      }
    };
    this.sendRequest(xhr, JSON.stringify({ label }));
  }

  /**
   * Performs an operation (suspend, kill, etc.) on a group of sessions.
   */
  public performSessionOp(
    op: string,
    sessionIds: string[],
    onSuccess: () => void,
    onError: (error: string) => void
  ) {
    if (!sessionIds.length) { return; }

    const timestamp = new Date().getTime();
    for (const sessionId of sessionIds) {
      // do not set the last user action if the session state is a derivative of the target action
      const session = this.displayModel?.model?.sessions?.find?.(session => session.id === sessionId);
      if (!session || 
          (session && actionAllowed(op, session))
      ) {
        this.lastUserActions.set(sessionId, {
          name: op,
          sessionId,
          timestamp 
        });
        this.markNewSessionUsed(sessionId, true);
      }
    }
    this.fire('set-user-actions', this.lastUserActions);
    this.fire('set-new-sessions', this.newSessions);
    const xhr = new XMLHttpRequest();
    xhr.open('get', `${this.urlPrefix}${op}_sessions?sessionIds=${sessionIds.join(',')}`);
    xhr.onload = () => {
      handle401(xhr);

      this.inProgressOp = false;
      this.pollIfNecessary();
      onSuccess();

      this.fire('session-operation', op, sessionIds);
    };

    xhr.onerror = () => {
      handle401(xhr);

      this.inProgressOp = false;
      this.pollIfNecessary();
      if (xhr.statusText !== 'abort') {
        let err = '';
        if (op === 'shutdown') {
          err = 'Error shutting down sessions.';
        } else if (op === 'kill') {
          err = 'Error force quitting sessions.';
        } else if (op === 'suspend') {
          err = 'Error suspending sessions.';
        }

        err += '\n' + xhr.responseText;

        onError(err);
        this.fire('error', new Error(err));
      }
    };

    this.inProgressOp = true;
    this.cancelActiveUpdate(); // We are sending a request that will invalidate this model anyway so cancel it
    this.sendRequest(xhr);
  }

  /**
   * Retrieves all the jobs associated with the given session.
   */
  public getSessionJobs(
    session: ISession,
    onSuccess: (result: ISessionJobResult) => void,
    onError: (error: string) => void
  ) {
    const xhr = new XMLHttpRequest();
    xhr.open('post', `${this.rpcUrlPrefix}job_launcher_rpc/get_jobs`);
    xhr.setRequestHeader('Content-Type', 'application/json');
    xhr.onload = () => {
      handle401(xhr);

      let result: ISessionJobResult | null = null;

      try {
        result = JSON.parse(xhr.responseText);
      } catch (e) {
        const message = 'Could not parse sesssion job response: ' + xhr.responseText;
        onError(message);
        this.fire('error', new Error(message));
      }
      
      if (result !== null) {
        result.session = session;
        result.jobs.sort((a, b) => new Date(b.submissionTime) > new Date(a.submissionTime) ? 1 : -1);
        onSuccess(result);
        this.fire('get-session-jobs', result.session, result.jobs);
      }
    };
    xhr.onerror = () => {
      handle401(xhr);

      if (xhr.statusText !== 'abort') {
        const message = 'Could not get session job info: ' + xhr.status + ' - ' + xhr.statusText;
        onError(message);
        this.fire('error', new Error(message));
      }
    };

    // Look for jobs tagged with this session's ID. Note that even though this is a short
    // (8-character) ID, we don't need to worry about collisions since session IDs are guaranteed
    // unique per user, and RPC only returns results for the current user.
    this.sendRequest(
      xhr,
      JSON.stringify({
        kwparams: {
          tags: [ session.id ]
        },
        method: 'get_jobs'
      })
    );
  }

  public getJob(
    id: string,
    onSuccess: (result: IJobResult) => void,
    onError: (error: string) => void
  ) {
    this.handleGetJob(id, 'get_job', onSuccess, onError);
  }
  
  public async getAuditedJobs(offset = 0, limit = 5): Promise<IJob[]> {
    if (!this.csrfToken || this.csrfToken === '') {
      return [];
    }

    // Query Workbench to get the user's audited jobs
    const response = await fetch(`${this.rpcUrlPrefix}/get_completed_audited_jobs`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        'X-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'get_completed_audited_jobs',
        params: [
          {
            offset,
            limit
          }
        ]
      })
    });

    handle401(response);

    let result: IAuditedJobsResult;
    try {
      result = await response.json();
    } catch (e) {
      const message = 'Could not parse audited job list';
      throw Error(message);
    }

    if (result.error) {
      const message = `Could not get audited job list: ${result.error?.message}`;
      throw Error(message);
    }

    if (!result.result || !result.audited_jobs) {
      return [];
    }

    const auditedJobs: IJob[] = result.audited_jobs;
    HomepageClient.formatter.apply(auditedJobs, 'submissionTime', HomepageClient.formatter.formatTime());
    HomepageClient.formatter.apply(auditedJobs, 'lastUpdateTime', HomepageClient.formatter.formatTime());

    auditedJobs.sort((a, b) => new Date(b.submissionTime).getTime() - new Date(a.submissionTime).getTime());
    
    return auditedJobs;
  }

  public getCompletedAuditedJobs(): IJob[] {
    return this.completedAuditedJobs;
  }

  public getAuditedJobDetails(
    auditedJobId: string,
    onSuccess: (result: IAuditDetailsResult) => void,
    onError: (error: string) => void
  ): void {
    const xhr = new XMLHttpRequest();
    xhr.open('post', `${this.rpcUrlPrefix}job_launcher_rpc/get_auditing_details`);
    xhr.setRequestHeader('Content-Type', 'application/json');
    xhr.onload = () => {
      handle401(xhr);
  
      let result: IAuditDetailsResult | null = null;
      try {
        result = JSON.parse(xhr.responseText);
      } catch (e) {
        const message = 'Could not parse audited job details: ' + xhr.responseText;
        onError(message);
        this.fire('error', new Error(message));
        return;
      }
  
      if (result !== null) {
        onSuccess(result);
      }
    };
    xhr.onerror = () => {
      handle401(xhr);
  
      if (xhr.statusText !== 'abort') {
        const message = `Could not get audited job details: ${xhr.status} - ${xhr.statusText}`;
        onError(message);
        this.fire('error', new Error(message));
      }
    };
    this.sendRequest(
      xhr,
      JSON.stringify({
        method: 'get_auditing_details',
        params: [auditedJobId]
      })
    );
  }


  public async downloadAuditDetails(auditedJobId: string) {
    const response = await fetch(`${this.rpcUrlPrefix}job_launcher_rpc/download_audited_job_details`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        'Accept': 'application/octet-stream',
        'X-Rs-Csrf-Token': this.getCsrfToken(),
      },
      body: JSON.stringify({ method: 'download_audited_job_details', params: [ auditedJobId ]}),
    });

    if (!response.ok) {
      throw new Error('Failed to download audited job details');
    }

    const blob = await response.blob();
    const url = window.URL.createObjectURL(blob);
      
    // Create a temporary link element to trigger the download
    const a = document.createElement('a');
    a.style.display = 'none'; // Make it invisible
    a.href = url;
    a.download = `audited_job_details_${auditedJobId}.zip`;
    a.click();

    // Clean up the URL object after the download
    setTimeout(() => {
      window.URL.revokeObjectURL(url);
    }, 100);
  }

  public getAuditedJob(
    id: string,
    onSuccess: (result: IAuditedJobResult) => void,
    onError: (error: string) => void
  ) {    
    this.handleGetJob(id, 'get_audited_job', onSuccess, onError);
  }

  private handleGetJob(
    id: string,
    method: string,
    onSuccess: (result: any) => void,
    onError: (error: string) => void
  ) {
    const xhr = new XMLHttpRequest();
    xhr.open('post', `${this.rpcUrlPrefix}job_launcher_rpc/${method}`);
    xhr.onload = () => {
      handle401(xhr);

      let result: IJobResult | null = null;
      try {
        result = JSON.parse(xhr.responseText);
      } catch (e) {
        const message = 'Could not parse job details: ' + xhr.responseText;
        onError(message);
        this.fire('error', new Error(message));
      }

      if (result !== null) {
        onSuccess(result);
      }
    };
    xhr.onerror = () => {
      handle401(xhr);

      if (xhr.statusText !== 'abort') {
        const message = `Could not ${method} details: ${xhr.status} - ${xhr.statusText}`;
        onError(message);
        this.fire('error', new Error(message));
      }
    };
    this.sendRequest(
      xhr,
      JSON.stringify({
        method,
        params: [ id ]
      })
    );
  }

  /**
   * Determines whether there's an active (pending or running) job for the given session.
   */
  public isSessionJobActive(
    session: ISession,
    onResult: (result: boolean) => void,
    onError: (error: string) => void
  ) {
    const xhr = new XMLHttpRequest();
    xhr.open('post', `${this.rpcUrlPrefix}job_launcher_rpc/get_jobs`);
    xhr.setRequestHeader('Content-Type', 'application/json');
    xhr.onload = () => {
      handle401(xhr);

      let result: ISessionJobResult | null = null;

      try {
        result = JSON.parse(xhr.responseText);
      } catch (e) {
        const message = 'Could not find running job: ' + xhr.responseText;
        onError(message);
        this.fire('error', new Error(message));
      }

      if (result !== null && result.jobs) {
        // If any jobs were returned, the session has an active job
        onResult(result.jobs.length > 0);
      }
    };
    xhr.onerror = () => {
      handle401(xhr);

      if (xhr.statusText !== 'abort') {
        const message =
          'Could not determine session job state: ' + xhr.status + ' - ' + xhr.statusText;
        onError(message);
        this.fire('error', new Error(message));
      }
    };

    // Look for pending or running jobs tagged with this session's ID. We only return the ID field
    // since we only need a count of jobs
    this.sendRequest(
      xhr,
      JSON.stringify({
        kwparams: {
          fields: [ 'id' ],
          statuses: [ 'Pending', 'Running' ],
          tags: [ session.id ]
        },
        method: 'get_jobs'
      })
    );
  }

  /**
   * Initiates the request to update the model with data from the server. This is invoked only
   * once, on startup; afterwards, the callback is invoked every time new data is received.
   */
  public beginPoll(callback: (model: DisplayModel, updatedSessions: string[]) => void) {
    this.callback = callback;

    this.pollIfNecessary();
  }


  private scheduleJobOutputStream(): boolean {
    if (this.jobOutputStreamScheduled)
      return true;

    const now = Date.now();
    if (this.lastJobOutputStreamStart == 0) {
      return false; // let caller start it right away
    }

    const delta = now - this.lastJobOutputStreamStart;
    if (delta < MIN_STATUS_STREAM_MILLIS) {
      this.jobOutputStreamScheduled = true;

      const waitTime = MIN_STATUS_STREAM_MILLIS - delta;

      window.clearTimeout(this.jobOutputStreamTimer);

      this.jobOutputStreamTimer = window.setTimeout(() => {
        this.jobOutputStreamScheduled = false;
        this.lastJobOutputStreamStart = 0;
        this.restartJobOutputStream();
      }, waitTime);
      return true;
    }
    else {
      return false;
    }
  }


  /**
   * Starts a long-running HTTP request for job output. This HTTP request remains open indefinitely
   * as the server emits new job output JSON entries into the response.
   */
  public startJobOutputStream(jobId: string, callback: (output: IJobOutput) => void, closeCallback: () => void) {
    const streamData = {
      id: jobId,
      audited: false,
      method: 'output_stream'
    }
    this.handleStartJobOutputStream(streamData, callback, closeCallback);
  }

  /**
   * Starts a long-running HTTP request for audited job output. This HTTP request remains open indefinitely
   * as the server emits new job output JSON entries into the response.
   */
  public startAuditedJobOutputStream(jobId: string, callback: (output: IJobOutput) => void, closeCallback: () => void) {
    const streamData = {
      id: jobId,
      audited: true,
      method: 'audited_job_output_stream'
    }
    this.handleStartJobOutputStream(streamData, callback, closeCallback);
  }

  private handleStartJobOutputStream(
    streamData: StreamData,
    callback: (output: IJobOutput) => void,
    closeCallback: () => void
  ) {
    if (this.jobOutputStreamData !== null) {
      if (this.jobOutputStream !== null) {
        if (this.jobOutputStreamData.id !== streamData.id) {
          this.jobOutputStream.close();
          this.jobOutputStream = null;
          this.jobOutputStreamData = null;
        } else {
          return;
        }
      }
    }
    this.jobOutputStreamData = streamData;
    this.jobOutputStreamCallback = callback;
    this.jobOutputStreamCloseCallback = closeCallback;

    if (this.scheduleJobOutputStream())
      return; // it will run later

    if (!this.pageIsHidden() || this.hasPendingNotifications()) {
      this.lastJobOutputStreamStart = Date.now();

      const stream = new HttpStream<IJobOutput>(
        `${this.rpcUrlPrefix}job_launcher_rpc/${streamData.method}`,
        this.csrfToken,
        callback,
        (error: string) => {
          this.onError(error);
          this.fire('error', new Error(error));
        },
        () => {
          closeCallback(); // Let caller know the stream was closed
          // Unless the stream has been ended, restart it
          if (this.jobOutputStreamData !== null && this.jobOutputStream !== null && !this.jobOutputStream.getClosedExplicitly()) {
            this.jobOutputStream = null;
            this.handleStartJobOutputStream(streamData, callback, closeCallback);
          }
        }
      );
      this.jobOutputStream = stream;

      stream.begin({
        method: streamData.method,
        params: [
          '', // no specific session
          streamData.id // the job requested
        ]
      });
    }
  }

  public endJobOutputStream() {
    const stream = this.jobOutputStream;
    if (stream !== null) {
      stream.close();
      this.jobOutputStream = null;
      this.jobOutputStreamData = null;
    }
  }

  public setOutputStreamIdleTimeout(idleMillis : number) {
    if (this.jobOutputStream !== null)
      this.jobOutputStream.setIdleTimeout(idleMillis);
  }

  private scheduleJobStatusStream(): boolean {
    if (this.jobStatusStreamScheduled)
      return true;

    if (this.lastJobStatusStreamStart == 0) {
      return false; // let caller start it right away
    }

    const delta = Date.now() - this.lastJobStatusStreamStart;
    if (delta < MIN_STATUS_STREAM_MILLIS) {
      this.jobStatusStreamScheduled = true;

      const waitTime = MIN_STATUS_STREAM_MILLIS - delta;

      window.clearTimeout(this.jobStatusStreamTimer);

      this.jobStatusStreamTimer = window.setTimeout(() => {
        this.jobStatusStreamScheduled = false;
        this.lastJobStatusStreamStart = 0;
        this.restartJobStatusStream();
      }, waitTime);
      return true;
    }
    else {
      return false;
    }
  }

  private restartJobStatusStream() {
    if (this.jobStatusStreamData !== null)
      this.handleStartJobStatusStream(this.jobStatusStreamData, this.jobStatusStreamCallback);
  }

  private restartJobOutputStream() {
    if (this.jobOutputStreamData !== null && this.jobOutputStreamCallback && this.jobOutputStreamCloseCallback)
      this.handleStartJobOutputStream(this.jobOutputStreamData, this.jobOutputStreamCallback, this.jobOutputStreamCloseCallback);
  }

  private restartJobResourceStream() {
    if (this.jobResourceStreamData !== null)
      this.handleStartJobResourceStream(this.jobResourceStreamData, this.jobResourceStreamCallback);
  }

  private restartJobStreams() {
    this.restartJobStatusStream();
    this.restartJobOutputStream();
    this.restartJobResourceStream();
  }

  /**
   * Starts a long-running HTTP request for job status information.
   */
  public startJobStatusStream(jobId: string, callback: ((update: IJobStatusUpdate) => void) | null) {
    const streamData = {
      id: jobId,
      audited: false,
      method: 'status_stream'
    }
    this.handleStartJobStatusStream(streamData, callback);
  }

  /**
   * Starts a long-running HTTP request for job status information.
   */
  public startAuditedJobStatusStream(jobId: string, callback: ((update: IJobStatusUpdate) => void) | null) {
    const streamData = {
      id: jobId,
      audited: true,
      method: 'audited_job_status_stream'
    }
    this.handleStartJobStatusStream(streamData, callback);
  }

  private handleStartJobStatusStream(
    streamData: StreamData,
    callback: ((update: IJobStatusUpdate) => void) | null
  ) {
    if (this.jobStatusStreamData !== null) {
      if (this.jobStatusStream !== null && this.jobStatusStream.isStreaming()) {
        if (this.jobStatusStreamData.id !== streamData.id) {
          this.jobStatusStream.close();
          this.jobStatusStream = null;
          this.jobStatusStreamData = null;
          this.jobStatusStreamCallback = null;
        } else {
          return;
        }
      }
    }
    this.jobStatusStreamData = streamData;
    this.jobStatusStreamCallback = callback;

    // it will run later 
    if (this.scheduleJobStatusStream()) { return; }
    if (!callback) { return; }

    if (!this.pageIsHidden() || this.hasPendingNotifications()) {
      this.lastJobStatusStreamStart = Date.now();
      const stream = new HttpStream<IJobStatusUpdate>(
        `${this.rpcUrlPrefix}job_launcher_rpc/${streamData.method}`,
        this.csrfToken,
        callback,
        (error: string) => {
          this.onError(error);
          this.fire('error', new Error(error));
        },
        () => {
          if (this.jobStatusStream !== null && !this.jobStatusStream.getClosedExplicitly()) {
            this.jobStatusStream = null;
            // Closed by the server side. Start a new stream gated by the maximum rate
            this.handleStartJobStatusStream(streamData, callback);
          }
        }
      );

      this.jobStatusStream = stream;

      stream.begin({
        method: streamData.method,
        params: [
          '', // no specific session
          streamData.id // the job requested
        ]
      });
    }
  }

  public endJobStatusStream() {
    const stream = this.jobStatusStream;
    if (stream !== null) {
      stream.close();
      this.jobStatusStream = null;
      this.jobOutputStreamData = null;
      this.jobStatusStreamCallback = null;
    }
  }

  private scheduleJobResourceStream(): boolean {
    if (this.jobResourceStreamScheduled)
      return true;

    const now = Date.now();
    if (this.lastJobResourceStreamStart == 0) {
      return false; // let caller start it right away
    }

    const delta = now - this.lastJobResourceStreamStart;
    if (delta < MIN_STATUS_STREAM_MILLIS) {
      this.jobResourceStreamScheduled = true;

      const waitTime = MIN_STATUS_STREAM_MILLIS - delta;

      window.clearTimeout(this.jobResourceStreamTimer);

      this.jobResourceStreamTimer = window.setTimeout(() => {
        this.jobResourceStreamScheduled = false;
        this.lastJobResourceStreamStart = 0;
        this.restartJobResourceStream();
      }, waitTime);
      return true;
    }
    else {
      return false;
    }
  }

  /**
   * Starts a long-running HTTP request for job resource utilization.
   */
  public startJobResourceStream(
    jobId: string,
    callback: ((update: IJobResourceUtilization) => void) | null
  ) {
    const streamData = {
      id: jobId,
      audited: false,
      method: 'resource_utilization_stream'
    }
    this.handleStartJobResourceStream(streamData, callback);
  }

  public startAuditedJobResourceStream(
    jobId: string,
    callback: ((update: IJobResourceUtilization) => void) | null
  ) {
    const streamData = {
      id: jobId,
      audited: true,
      method: 'audited_job_resource_utilization_stream'
    }
    this.handleStartJobResourceStream(streamData, callback);
  }

  private handleStartJobResourceStream(
    streamData: StreamData,
    callback: ((update: IJobResourceUtilization) => void) | null
  ) {
    if (this.jobResourceStreamData !== null) {
      if (this.jobResourceStream !== null && this.jobResourceStream.isStreaming()) {
        if (this.jobResourceStreamData.id !== streamData.id) {
          this.jobResourceStream.close();
          this.jobResourceStream = null;
          this.jobResourceStreamData = null;
          this.jobResourceStreamCallback = null;
        } else {
          return;
        }
      }
    }

    this.jobResourceStreamData = streamData;
    this.jobResourceStreamCallback = callback;

    // it will run later
    if (this.scheduleJobResourceStream()) { return; }
    if (!callback) { return; }

    if (!this.pageIsHidden() || this.hasPendingNotifications()) {
      this.lastJobResourceStreamStart = Date.now();
      const stream = new HttpStream<IJobResourceUtilization>(
        `${this.rpcUrlPrefix}job_launcher_rpc/${streamData.method}`,
        this.csrfToken,
        callback,
        (error: string) => {
          this.onError(error);
          this.fire('error', new Error(error));
        },
        () => {
          if (this.jobResourceStreamData !== null &&
              this.jobResourceStream !== null &&
              !this.jobResourceStream.getClosedExplicitly()) {
            this.jobResourceStream = null;
            // Closed by the server side. Start a new stream gated by the maximum rate
            this.handleStartJobResourceStream(streamData, callback);
          }
        }
      );
      this.jobResourceStream = stream;

      stream.begin({
        method: streamData.method,
        params: [
          '', // no specific session
          streamData.id // the job requested
        ]
      });
    }
  }

  public endJobResourceStream() {
    const stream = this.jobResourceStream;
    if (stream !== null) {
      stream.close();
      this.jobResourceStream = null;
      this.jobResourceStreamData = null;
    }
  }

  public setAutoJoin(autoJoin: boolean) {
    this.autoJoin = autoJoin;
    window.localStorage.setItem(AUTO_JOIN, JSON.stringify(this.autoJoin));
    if (!autoJoin) {
      this.setPendingAutoJoin(null);
    }
    this.fire('set-auto-join',  autoJoin);
  }

  public setPendingAutoJoin(newSession?: INewSession | null) {
    if (newSession !== this.pendingAutoJoin) {
      if (newSession && !newSession.when) { newSession.when = Date.now(); }
      this.pendingAutoJoin = newSession || null;
      window.clearTimeout(this.autoJoinTimer);
      if (!this.pendingAutoJoin) {
        // send an event now if the auto join has been cleared
        this.fire('set-pending-auto-join', this.pendingAutoJoin);
      }

      // check every second on the auto-join to monitor time elapsed
      const checkAutoJoin = (lastCheck: number) => {

        if (this.pendingAutoJoin) { 
          const now = Math.ceil(Date.now() / 1000) * 1000;
          if (now - this.pendingAutoJoin.when > AUTO_JOIN_SHOW) {
            this.fire('set-pending-auto-join', this.pendingAutoJoin);
          }
          const diff = Math.max(0, Math.min(1000, now - lastCheck));
          this.autoJoinTimer = window.setTimeout(() => {
            checkAutoJoin(now);
          }, diff);
        }
      };


      checkAutoJoin(Date.now());
    }
  }

  public getAutoJoin() {
    return this.autoJoin;
  }

  public isSessionPendingAutoJoin(id: string) {
    if (!this.autoJoin || !this.pendingAutoJoin) return false;
    return this.pendingAutoJoin.id === id;
  }

  public getNotifyByDefault() {
    if (typeof Notification === 'undefined') {
      return false;
    }
    // This should only happen when notifications were enabled in the past but
    // later revoked, and won't take effect until after a reload.
    if (Notification.permission !== 'granted') {
      this.setNotifyByDefault(false);
      return false;
    }
    return this.notifyByDefault;
  }

  public setNotifyByDefault(value: boolean) {
    this.notifyByDefault = value;
    window.localStorage.setItem(NOTIFY_BY_DEFAULT, JSON.stringify(this.notifyByDefault));
    this.fire('set-notify', value);
  }

  public hasPendingNotifications() {
    return this.sessionsNeedingNotifications.size != 0;
  }

  /**
   * Launches a new session. Note that the session ID must already be allocated.
   */
  public async launchSession(
    session: INewSession,
    params: LaunchSpec,
    username: string,
    workbench: string,
    deleteSessionOnFailure: boolean,
    forceNav = false,
    autoJoin = this.getAutoJoin(),
    notify = this.getNotifyByDefault()
  ) {

    const timestamp = new Date().getTime();
    const existingSession = this.displayModel?.model?.sessions?.find?.(ses => ses.id === session.id);

    this.lastUserActions.set(session.id, {
      name: existingSession?.workbench === RStudio ? 'resume' : 'launch',
      sessionName: params.name,
      sessionId: session.id,
      timestamp 
    });
    this.fire('set-user-actions', this.lastUserActions);
    this.setPendingAutoJoin();

    // set the last-used workbench to the current second 
    this.favoriteWorkbenches[workbench] = Math.floor(Date.now() / 1000);
    window.localStorage.setItem(FAVORITE_WORKBENCHES, JSON.stringify(this.favoriteWorkbenches));

    // open the status stream now
    // ensure we are listening for job status events while launching
    this.newSessionLaunch = true;
    this.startStatusStream();

    // we have a new session URL, but no session yet; invoke a session launch with the
    // desired parameters
    const requestBody = JSON.stringify({
      kwparams: {
        launch_parameters: params,
        session_url: session.url,
        username: username
      },
      method: 'launch_session'
    });

    const response = await fetch(`${this.rpcUrlPrefix}job_launcher_rpc/launch_session`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        ...(this.csrfToken && { 'X-RS-CSRF-Token': this.csrfToken })
      },
      body: requestBody
    });

    handle401(response);

    let responseJson: JSONPrimitive = {};
    try {
      responseJson = await response.json();
    } catch (err) {
      console.error(err);
      throw Error('There was an error parsing the response from the server');
    }

    if (response.status !== 200) {
      // display some error string from the response here
      throw Error(`Could not start the session.\n${response.statusText}\n`);
    }

    if (typeof responseJson.error === 'undefined') {
      this.forceNav = forceNav;
      this.setAutoJoin(autoJoin);
      if (autoJoin) {
        this.setPendingAutoJoin(session);
      }

      // If launching an R session, we need to inform the IDE that we were launched via the launcher
      if (this.pendingAutoJoin && workbench === RStudio) {
        this.pendingAutoJoin.url = `${this.pendingAutoJoin.url}?launcher=1`;
      }

      if (notify) {
        this.sessionsNeedingNotifications.add(session.id);
      }

      this.reloadModelNow();
      return;
    }

    // launched failed
    if (deleteSessionOnFailure) {
      this.deleteSessionDir(session.id);
    }

    // notify user of failure
    const error: ILaunchError = responseJson.error;
    throw error;
  }

  /**
   * Returns the CSRF token currently accepted by the server.
   */
  public getCsrfToken(): string {
    return this.csrfToken || '';
  }

  /**
   * Reloads the model immediately by requesting updated data as of time 0 (all data)
   */
  public reloadModelNow() {
    this.poll(0);
  }

  /**
   * Loads a prepared display model; feeds it into the callback (updating the display) and
   * navigates if necessary.
   */
  private loadModel(displayModel: DisplayModel) {
    // cache reference to model
    this.displayModel = displayModel;
    this.lastUserActions.clear();
    this.fire('set-user-actions', this.lastUserActions);

    this.callback?.(this.displayModel, []);

    this.fire('load-model', displayModel.model);

    // process pending session, if any
    for (const session of this.displayModel.model.sessions) {
      const failed = [ 'canceled', 'killed', 'failed', 'finished' ].includes(session.activity_state);
      if (failed) {
        this.markNewSessionUsed(session.id);
      }

      if ((session.activity_state === 'running' || failed) &&
          typeof Notification !== 'undefined' && Notification.permission === 'granted' &&
          this.sessionsNeedingNotifications.delete(session.id)) {
        // Use the Workbench logo as the icon on the notification (this may not
        // work on all operating systems or browsers, but it's nice when it does).
        let icon: string = rstudioLogo;
        switch(session.workbench) {
        case JupyterLab:
          icon = jupyterLabLogo;
          break;
        case JupyterNotebook:
          icon = jupyterNotebookLogo;
          break;
        case VSCode:
          icon = vsCodeLogo;
          break;
        case Positron:
          icon = positronLogo;
          break;
        }
        new Notification(
          `Workbench Session ${failed ? 'Failed to Start' : 'Ready'}`,
          { body: `"${session.display_name}" ${failed ? 'did not start correctly' : 'is now ready'}.`,
            icon: icon,
            tag: 'posit-workbench' });
      }

      if (!this.pendingAutoJoin) { continue; }
      if (session.id !== this.pendingAutoJoin.id) { continue; }
      if (failed) { this.setPendingAutoJoin(); continue; }

      this.pendingAutoJoin.activity_state = session.activity_state;
      this.pendingAutoJoin.status_detail = session.status_detail ?? '';

      if (session.activity_state === 'running' || this.forceNav) {
        // that event's handlers should not cause a navigation
        this.fire('auto-join-session', session);
        window.clearTimeout(this.autoJoinTimer);
        this.autoJoinTimer = window.setTimeout(() => {
          // this delay is aesthetic almost guaranteed to cause issues with jest
          this.markNewSessionUsed(session.id);
          navigate(session.url, true);
        }, AUTO_JOIN_TRAN_DELAY);
        return;
      }
    }
  }

  private pollIfNecessary() {
    // begin a new request if we don't have one in flight
    if (!this.activeUpdate) {
      this.poll(this.timestamp);
    }
  }


  /**
   * look through all of the jobs in the jobs array and look up their exit
   * codes using getJob. 
   */
  public checkForAbnormalExits(jobs: IJob[]): IJob[] {
    let result: IJob[] = [];
    if (jobs?.length) {
      if (jobs.length) {
        for (let j = 0; j < jobs.length; j++) {
          const job = jobs[j];
          if (typeof job.exitCode === 'number' && 
              ![ 0, 100, 101, 102, 143 ].includes(job.exitCode) &&
              job.status.toLowerCase() === 'finished') {
            result.push(job);
          }
        }
      }
    }
    if (result.length) {
      const sortedResult = result.sort((a, b) => { 
        const aTime = new Date(a.submissionTime);
        const bTime = new Date(b.submissionTime);
        if (aTime > bTime) return -1;
        if (bTime > aTime) return 1;
        return 0;
      });
      result = sortedResult;
    }
    return result;
  }

  public getLastUserAction(sessionId: string): UserAction | undefined {
    return this.lastUserActions.get(sessionId);
  }

  public getLastUserActions() {
    const result = new Map<string, UserAction>();
    for (const [ key, value ] of this.lastUserActions.entries()) {
      result.set(key, { ...value });
    }
    return result;
  }

  public getNewSessions(): string[] { 
    return this.newSessions.slice();
  }

  public markNewSessionUsed(sessionId: string, quiet = false) {
    for (let s = 0; s < this.newSessions.length; s++) {
      if (this.newSessions[s] === sessionId) {
        this.newSessions.splice(s, 1);
        break;
      }
    }
    window.localStorage.setItem(NEW_SESSIONS, JSON.stringify(this.newSessions));
    if (!quiet) {
      this.fire('set-new-sessions', this.newSessions);
    }
  }

  public dismissAbnormalExits() {
    window.localStorage.setItem(ABNORMAL_EXITS, JSON.stringify(this.abnormalJobIds));
  }

  private disconnectRetry() {
    // assume that we are dead in the water, start a series of delays to re-poll for connection
    // fire an event to the homepage to display an error
    const retryIntervals = this.retryIntervals;
    const retryPoll = async (currentTry = this.retryCount) => {
      if (!this.activeUpdate) { return; }

      this.retryCount = currentTry;
      window.clearTimeout(this.retryTimer);
      try {
        const response = await fetch(`${this.urlPrefix}model?timestamp=0`, {
          method: 'GET',
          headers: {
            ...(this.csrfToken && { 'X-RS-CSRF-Token': this.csrfToken })
          }
        });

        handle401(response);

        // parsing should succeed, otherwise the response isn't valid
        await response.json() as IModel;
        this.poll(0, true);
      } catch (err) {
        // it's severe if we reach the end of retry intervals
        if (currentTry > 3) {
          this.fire('server-disconnect', currentTry === retryIntervals.length - 1);
        }
        this.retryTimer = window.setTimeout(
          () => { retryPoll(Math.min(currentTry + 1, retryIntervals.length - 1)); },
          retryIntervals[currentTry] * 1000
        );
      }
    };
    if (!this.activeUpdate) { return; }
    if (this.activeUpdate.readyState === XMLHttpRequest.DONE && 
        (this.activeUpdate.status === 0 || this.activeUpdate.status >= 500) &&
          this.activeUpdate.statusText !== 'abort') {
      retryPoll();
    }
    return;
  }

  public getFavoriteWorkbench(availableWorkbenches: string[] = []): string {
    // empty array means all workbenches
    if (!availableWorkbenches.length) {
      availableWorkbenches = Object.keys(this.favoriteWorkbenches);
    } else {
      availableWorkbenches = Object.keys(this.favoriteWorkbenches).filter(workbench => availableWorkbenches.includes(workbench));
    }
    
    const maxCountWorkbench: [ string, number ] = [ '', 0 ];
    for (const workbench of availableWorkbenches) {
      const timestamp = this.favoriteWorkbenches[workbench] || 0;
      if (timestamp > maxCountWorkbench[1]) { 
        maxCountWorkbench[0] = workbench;
        maxCountWorkbench[1] = timestamp;
      }
    }

    return maxCountWorkbench[0];
  }

  /**
   * Starts a new XmlHTTPRequest for the raw data model. The server typically does not return data
   * if the request is less than 30s in the past (or unless new results arrive before then), so
   * pass timestamp = 0 to force a refresh.
   *
   * Automatically calls itself to perform another model refresh when complete.
   */
  private poll(timestamp: number, forceRefresh = false, delay = -1) {

    if (this.inProgressOp || this.haltPolling) {
      window.clearTimeout(this.retryTimer);
      return;
    }

    // Cancel any existing model update to ensure that we don't stack requests
    this.cancelActiveUpdate();

    // Create a new XHR to manage the model update
    const xhr = new XMLHttpRequest();
    const delaySuffix = delay != -1 ? '&delay=' + delay : '';
    xhr.open('GET', `${this.urlPrefix}model?timestamp=${timestamp}` + delaySuffix);
    xhr.onload = () => {
      handle401(xhr);
      // cancel all load logic if we definitely don't have a valid response
      // some 400 errors are technically still valid within workbench
      if (xhr.status >= 500) { return; }

      window.clearTimeout(this.retryTimer);
      if (this.retryCount > 3) {
        this.fire('server-reconnect');
      }
      this.retryCount = 0;

      let result: IModel;
      let hasActiveJobs = false;

      let delay = -1;

      const contentType = xhr.getResponseHeader('Content-Type');
      const contentLength = xhr.getResponseHeader('Content-Length') || '';
      if (contentType?.startsWith('text/html') && parseInt(contentLength, 10) > 256) {
        // This endpoint should return JSON. If it returns a long HTML page, the user is likely
        // signed out; redirect them to the sign-in page.
        const message = 'You must sign in to view this page.';
        this.onError?.(message);
        this.fire('error', new Error(message));
        navigate('../../../auth-sign-in');
        return;
      }

      // use "startsWith" because there could be an encoding hint
      // a regular equality would fail if that were the case
      if (contentType?.startsWith('application/json')) {
        try {
          result = JSON.parse(xhr.responseText);
          hasActiveJobs = hasAnActiveJob(result.jobs);
          this.hasActiveJobs = hasActiveJobs;
        } catch (e) {
          const message =
            'Could not parse model data: ' +
            xhr.responseText +
            ' (' +
            xhr.getResponseHeader('Content-Type') +
            ')';
          this.onError?.(message);
          this.fire('error', new Error(message));
          return;
        }

        if (result.error) {
          const message = 'Error loading session information: ' + result.error;
          this.onError?.(message);
          this.fire('error', new Error(message));
          return;
        }

        this.sessionExpiration.model = result;

        let foundDifference = this.displayModel?.model?.sessions?.length !== result.sessions?.length ||
                              this.displayModel?.jobs.length !== result.jobs.length;
        const sessionIds: string[] = [];

        // check the last user actions list -- if any entry is more than 30 seconds old, then
        // something is probably wrong. Force a reload in that case.
        const now = Date.now();
        for (const lastUserAction of this.lastUserActions.values()) {
          const then = new Date(lastUserAction.timestamp).valueOf();
          if (now - then > USER_ACTION_STALE) {
            forceRefresh = true;
            break;
          }
        }

        for (const session of result.sessions || []) {
          const existingSession = this.displayModel?.model?.sessions?.find?.(ses => ses.id === session.id) as ISessionPrimitive;
          sessionIds.push(session.id);
          
          if (!foundDifference && !forceRefresh) {
            foundDifference = isSessionDifferent(existingSession, session);
          }
        }

        if (!foundDifference && !forceRefresh) {
          for (const job of result.jobs) {
            const existingJob = this.displayModel?.jobs.find(j => j.id === job.id);
            if (isJobDifferent(existingJob, job)) { 
              foundDifference = true;
              break; 
            }
          }
        }

        // remove "stale" ids that are no longer part of the model
        for (let s = this.newSessions.length - 1; s >= 0; s--) {
          const sessionId = this.newSessions[s];
          if (!sessionIds.includes(sessionId)) {
            this.newSessions.splice(s, 1);
          }
        }

        window.localStorage.setItem(NEW_SESSIONS, JSON.stringify(this.newSessions));
        this.fire('set-new-sessions', this.newSessions);

        // save the clear-vscode-db-on-logout option so it can be accessed by code server products
        if (result.clear_vscode_db_on_logout !== undefined && !result.clear_vscode_db_on_logout) {
          window.localStorage.setItem(CLEAR_VSCODE_DB_ON_LOGOUT, result.clear_vscode_db_on_logout.toString());
          this.clearVSCodeDbOnLogout = false;
        } else {
          window.localStorage.setItem(CLEAR_VSCODE_DB_ON_LOGOUT, 'true');
          this.clearVSCodeDbOnLogout = true;
        }

        if (result.clear_positron_db_on_logout !== undefined && !result.clear_positron_db_on_logout) {
          window.localStorage.setItem(CLEAR_POSITRON_DB_ON_LOGOUT, result.clear_positron_db_on_logout.toString());
          this.clearPositronDbOnLogout = false;
        } else {
          window.localStorage.setItem(CLEAR_POSITRON_DB_ON_LOGOUT, 'true');
          this.clearPositronDbOnLogout = true;
        }

        // check for a difference between last load and current load
        // perform the check whenever there is a difference in the job list
        const abnormalExits = this.checkForAbnormalExits(result.jobs);
        const abnormalJobIds = abnormalExits.map(job => job.id.slice(-12));
        const listsEqual = abnormalJobIds.length === this.abnormalJobIds.length &&
          abnormalJobIds.findIndex((id, index) => this.abnormalJobIds[index]?.slice(-12) !== id) === -1;
        if (!listsEqual) {
          this.abnormalJobIds = abnormalJobIds;
          this.fire('abnormal-exits', abnormalExits.slice());
        }

        // save timestamp for replay
        this.timestamp = result.timestamp;

        // Load the new model into the UI only if something changes
        if (!result.sessions?.length || foundDifference || forceRefresh) {
          this.loadModel(new DisplayModel(result, this));
          this.sessionExpiration.applyDiff(this.sessionExpiration.diffExpirations(result.sessions.map(s => s.id)));
        }

        // on the first "no change" model response after a status change event, need to poll
        // again in 5 seconds to deal with latency added by job launcher load balancing and polling
        // in slurm.
        if (this.statusChangePending && !foundDifference) {
          delay = 5;
        }
        this.statusChangePending = false;
      }

      // Poll again unless we're hidden *and* there are no session start
      // notifications users might be waiting on.
      if (!this.pageIsHidden() || this.hasPendingNotifications()) {
        this.poll(this.timestamp, false, delay);
        this.startStatusStream();
      }
      else
        this.cancelActiveUpdate();

      this.newSessionLaunch = false;
    };

    xhr.onerror = () => {
      handle401(xhr);

      // Report only errors with accompanying status text
      if (xhr.statusText.length > 0 && xhr.statusText !== 'abort') {
        const message =
          'Error HTTP/' + xhr.status + ' fetching session information: \'' + xhr.statusText + '\'';
        this.onError?.(message);
        this.fire('error', new Error(message));
      }
    };

    // Save the XHR and submit it
    this.activeUpdate = xhr;
    this.activeUpdate.addEventListener('readystatechange', this.disconnectRetry);
    this.sendRequest(xhr);
  }

  /**
   * Is the page currently hidden? (e.g. in a browser tab that's not active) We don't generally
   * want to keep refreshing the model if it is.
   */
  private pageIsHidden() {
    return document.hidden ?? false;
  }

  /**
   * Cancels the currently running XmlHTTPRequest for updated model information, if any.
   */
  private cancelActiveUpdate() {
    if (this.activeUpdate !== null) {
      this.activeUpdate.removeEventListener('readystatechange', this.disconnectRetry);
      this.activeUpdate.abort();
      this.activeUpdate = null;
    }
  }

  private cancelStatusStream() {
    if (this.statusStream !== null) {
      this.statusStream.close();
      this.statusStream = null;
    }
  }

  // Leave the jobIds in place but stop streaming for when we go invisible
  private cancelJobStreams() {
    if (this.jobStatusStream !== null) {
      this.jobStatusStream.close();
      this.jobStatusStream = null;
    }
    if (this.jobResourceStream !== null) {
      this.jobResourceStream.close();
      this.jobResourceStream = null;
    }
    if (this.jobOutputStream !== null) {
      this.jobOutputStream.close();
      this.jobOutputStream = null;
    }
  }

  public disconnect() {
    this.cancelActiveUpdate();
    this.cancelStatusStream();
    this.cancelJobStreams();
    this.haltPolling = true;
  }

  public reconnect() {
    this.haltPolling = false;
    this.inProgressOp = false;
    // After the poll, the status stream starts up if there are jobs that might be running
    this.poll(0, true);
    this.restartJobStreams();
  }

  public isStreaming(): boolean {
    return this.statusStream?.isStreaming() ?? false;
  }

  /**
   * Deletes the directory associated with the given session ID.
   */
  private async deleteSessionDir(sessionId: string) {
    // clean up session directory
    const response = await fetch('delete_session_dir', {
      method: 'POST',
      headers: {
        ...(this.csrfToken && { 'X-RS-CSRF-Token': this.csrfToken })
      },
      body: JSON.stringify({
        session_id: sessionId
      })
    });

    handle401(response);

    this.fire('delete-session-directory', sessionId);
  }

  private scheduleStatusStream(): boolean {
    if (this.statusStreamScheduled)
      return true;

    const now = Date.now();
    if (this.lastStatusStreamStart == 0) {
      return false; // let caller start it right away
    }

    const delta = now - this.lastStatusStreamStart;
    if (delta < MIN_STATUS_STREAM_MILLIS) {
      this.statusStreamScheduled = true;

      const waitTime = MIN_STATUS_STREAM_MILLIS - delta;

      window.clearTimeout(this.statusStreamTimer);

      this.statusStreamTimer = window.setTimeout(() => {
        this.statusStreamScheduled = false;
        this.lastStatusStreamStart = 0;
        this.startStatusStream();
      }, waitTime);
      return true;
    }
    else {
      return false;
    }
  }

  /**
   * Starts a long-running HTTP request for job status information. This HTTP request remains open
   * indefinitely as the server emits new job status JSON entries into the response.
   *
   * Does not self-restart if the HTTP request closes, but will be auto-restarted as part of the
   * model refresh (which occurs about every 30 seconds) when not running.
   */
  protected startStatusStream() {
    if (this.statusStream?.isStreaming() || this.statusStreamScheduled) {
      // do not proceed if already streaming or there's a time to start one.
      return;
    }

    if (this.scheduleStatusStream())
      return;

    if (this.pageIsHidden() && !this.hasPendingNotifications())
      return;

    // Only start the status stream if the last poll returned active jobs or we just launched a session
    // where this gets set to true.
    if (!this.hasActiveJobs && !this.newSessionLaunch)
    {
      return;
    }

    this.lastStatusStreamStart = Date.now();

    this.statusStream = new HttpStream<IJobStatusUpdate>(
      `${this.rpcUrlPrefix}job_launcher_rpc/status_stream`,
      this.csrfToken,
      (update: IJobStatusUpdate) => {
        if (update && this.displayModel) {
          let sessionJobFound = false;
          for (const session of this.displayModel.model.sessions) {
            if (!session.jobs || !session.jobs.length) {
              continue;
            }

            const existingJob = session.jobs.find(job => job.id === update.jobId);
            if (!existingJob) { continue; }

            sessionJobFound = true;
            if (existingJob.status !== update.status) {
              // add the session id to the newSessions list if the job transitions to running
              if (update.status === 'Running' && !this.newSessions.includes(session.id)) {
                this.newSessions.unshift(session.id);
                if (this.newSessions.length > 16) {
                  this.newSessions.pop();
                }
                window.localStorage.setItem(NEW_SESSIONS, JSON.stringify(this.newSessions));
                this.fire('set-new-sessions', this.newSessions);
              }
              this.statusChangePending = true;
              this.poll(0);
              break;
            }
          }
          // This may cause extra refreshes due to status events from workbench jobs but there's no way
          // to ensure the current model has any reference to a new session job.
          if (!sessionJobFound && update.status === 'Running') {
            this.statusChangePending = true;
            this.poll(0);
          }
        }
      },
      (error: string) => {
        console.log('status stream error: ' + error);
        this.statusStream = null;
        this.onError(error);
        this.fire('error', new Error(error));
      },
      () => {
        // Closed by the server side. Start a new stream gated by the maximum rate
        this.startStatusStream();
      }
    );

    this.statusStream.begin({
      method: 'status_stream',
      params: [
        '', // no specific session
        '*' // all jobs
      ]
    });
  }

  private sendRequest(xhr: XMLHttpRequest, payload?: string) {
    if (this.csrfToken) {
      xhr.setRequestHeader('X-RS-CSRF-Token', this.csrfToken);
    }

    if (payload) {
      xhr.send(payload);
    } else {
      xhr.send();
    }
  }

  public dumpModelContentsToString(): string {
    return this.displayModel?.model ? JSON.stringify(this.displayModel?.model, null, 2) : '';
  }

  public downloadModelContents() {
    const modelContentsString = this.dumpModelContentsToString();
    if (!modelContentsString)
      return;

    const name = `${new Date().toISOString()}-model.json`;
    const targetFile = new File([ modelContentsString ], name);
    const objUrl = URL.createObjectURL(targetFile);

    const aTag = document.createElement('a');
    aTag.href = objUrl;
    aTag.style.cssText = 'position: fixed; display: none;';
    aTag.setAttribute('download', name);

    document.body.appendChild(aTag);

    aTag.click();

    document.body.removeChild(aTag);

    URL.revokeObjectURL(objUrl);
  }

  public getDisplayModel() {
    return this.displayModel;
  }

  public getClearVSCodeDbOnLogout() {
    return this.clearVSCodeDbOnLogout;
  }

  public getClearPositronDbOnLogout() {
    return this.clearPositronDbOnLogout;
  }
}

export class OfflineModel extends HomepageClient {
  modelData: IModel;

  constructor(urlPrefix: string, model: IModel) {
    super(urlPrefix);
    this.modelData = model;
  }

  protected startStatusStream() { /* do nothing */ }

  public beginPoll(callback: (model: DisplayModel, updatedSessions: string[]) => void) {
    this.callback = callback;
    const displayModel = new DisplayModel(this.modelData, this);
    callback(displayModel, []);
  }

  public setAbnormalJobIds(jobIds: string[]) {
    this.abnormalJobIds = jobIds.slice();
  }

  public getSessionJobs(
    session: ISession,
    onSuccess: (result: ISessionJobResult) => void
  ) {
    const result = { session, jobs: session.jobs };
    onSuccess(result);
    this.fire('get-session-jobs', session, session.jobs);
  }

  public isSessionJobActive(
    session: ISession,
    onResult: (result: boolean) => void
  ) {
    onResult(session.jobs?.reduce<boolean>((active, job) => active || job.status === 'Running', false));
  }

  public loadVSCodeState(): Promise<void> {
    return Promise.resolve();
  }

  public loadPositronState(): Promise<void> {
    return Promise.resolve();
  }

}

