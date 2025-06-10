/*
 * Homepage.tsx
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
  INewSession,
  IPublishRecord,
  IRecentProject,
  ISession,
  JSONPrimitive
} from '../client/Interface';
import React from 'react';
import DisplayModel from '../client/DisplayModel';
import SessionInfo, { ISessionInfoProps } from '../session/SessionInfo';
import Modal, { IModalProps } from '../comps/Modal';
import HomepageClient, { 
} from '../client/HomepageClient';
import Published from '../Published';
import Session from '../session/Session';
import SessionTutorial from '../session/SessionTutorial';
import alert, { Alerts, dismissAlert, error as alertError } from '../alerts/Alerts';
import { showAbnormalExitsAlert } from '../alerts/AbnormalExits';
import { showAutoJoinAlert } from '../alerts/AutoJoinSession';
import { ISessionState, sessionStatus } from '../client/Status';
import { navigate } from '../client/Navigation';
import { showServerDisconnectAlert } from '../alerts/ServerDisconnectAlert';
import { RStudio, VSCode, Positron } from '../client/Workbenches';
import { SessionsTitle } from './SessionsTitle';
import { HomepageJobs } from './HomepageJobs';
import { HomepageProjects } from './HomepageProjects';
import { HomepageHeader } from './HomepageHeader';
import { LauncherDialog, LauncherDialogProps } from '../launcher/LauncherDialog';

interface IHomepageProps {
   display: DisplayModel;
   client: HomepageClient;
   resumeSession: string | null;
   projectId: string | null;
}

interface IHomepageState {
   jobShow: string;
   suspending: JSONPrimitive;
   launcherDialogProps: LauncherDialogProps;
   modalProps: IModalProps;
   sessions: ISession[];
   sessionInfoProps: ISessionInfoProps;
   errorExpanded: boolean
   completedAuditedJobs: IJob[];
   // Track pagination state for audited jobs list
   auditedJobsPage: number;
   maybeHasMoreJobs: boolean;
}

interface ISessionMap {
   id: string;
   isR: boolean;
   status: ISessionState;
   label: string;
}

const OpenFilesWarning =
   'All of the open files in the sessions will be closed without saving ' +
   'and, if applicable, any global environment data will be lost.';

let onEscape: (evt: KeyboardEvent) => void;

/**
 * The Homepage class is the top-level component housing state from the server, and maintains lists
 * of each collection (sessions, projects, etc).
 */
export default class Homepage extends React.Component<IHomepageProps, IHomepageState> {
  private sessionShown = false;
  private reconnectAlertTimer = -1;

  constructor(props: IHomepageProps) {
    super(props);

    this.setJobShow = this.setJobShow.bind(this);

    // suspending tracks when we started suspending certain jobs
    // to easily debounce strange states caused by launcher polling
    // inaccuracies
    this.state = {
      jobShow: 'current',
      completedAuditedJobs: [],
      auditedJobsPage: 0,
      maybeHasMoreJobs: true,
      suspending: {},
      launcherDialogProps: { 
        title: 'New Session',
        remote: props.client,
        onDismiss: () => {
          this.setState({ launcherDialogProps: { 
            ...this.state.launcherDialogProps,
            visible: false 
          } });
        }
      },
      modalProps: {},
      sessions: props.display.model.sessions,
      sessionInfoProps: { 
        remote: props.client,
        onDismiss: () => {
          this.setState({ sessionInfoProps: { ...this.state.sessionInfoProps, visible: false } });
        }
      },
      errorExpanded: false
    };

    props.client.onError = (error: string) => {
      alertError('Warning', error);
    };

    props.client.on('load-model', model => {
      const sessions = model.sessions;
      const sortedSessions = sessions.sort((x, y) => {
        return new Date(y.created).valueOf() - new Date(x.created).valueOf();
      });
      this.setState({ sessions: sortedSessions });
      // hide the info modal if the session is eliminated from the model
      if (this.state.sessionInfoProps.visible &&
         !sessions.find(session => session.id === this.state.sessionInfoProps.session?.id)) {
        this.setState({ sessionInfoProps: { ...this.state.sessionInfoProps, visible: false } });
      }
    });

    props.client.on('abnormal-exits', jobs => {
      showAbnormalExitsAlert(this.props.client, jobs);
    });

    props.client.on('set-pending-auto-join', newSession => {
      showAutoJoinAlert(this.props.client, newSession);

      // remove old listener if it exists
      window.removeEventListener('keyup', onEscape);

      // add an escape key handler to the window
      onEscape = (evt: KeyboardEvent) => {
        if (evt.key === 'Escape') {
          evt.stopPropagation();
          window.removeEventListener('keyup', onEscape);
          this.props.client.setPendingAutoJoin();
        }
      };

      window.addEventListener('keyup', onEscape);

    });

    props.client.on('server-disconnect', severe => {
      showServerDisconnectAlert(this.props.client, severe);
    });

    props.client.on('server-reconnect', () => {
      window.clearTimeout(this.reconnectAlertTimer);
      alert({
        type: 'info',
        title: 'Connection regained',
        description: 'Connection to Workbench has been reestablished'
      }, 'server-disconnect');
      this.reconnectAlertTimer = window.setTimeout(() => {
        dismissAlert('server-disconnect');
      }, 1500);
    });
  }

  private getSessionIDs(sessions = this.state.sessions): ISessionMap[] {
    return sessions.map(session => {
      return {
        id: session.id,
        isR: this.getIsRSession(session),
        label: session.label,
        status: sessionStatus(session)
      };
    }); 
  }

  public getSessionComponent(session: ISession) {
    const model = this.props.display.model;
    const lastUserAction = this.props.client.getLastUserAction(session.id);
    const [ sessionID ] = this.getSessionIDs([ session ]);
    const onRelabel = () => this.relabelSession(sessionID);
    const onSuspend = () => this.suspendSessions([ sessionID ]);
    const quit = () => this.shutdownSessions([ sessionID ]);
    const nav = (session: ISession, newTab?: boolean) => this.navigateSession(session, newTab);
    const info = (session: ISession, job?: IJob) => this.showSessionInfo(session, job);
    return (
      <Session
        session={ session }
        key={ session.id }
        lastUserAction={ lastUserAction }
        remote={ this.props.client }
        launcher={ model.launcher_sessions }
        onQuit={ quit }
        onNavigate={ nav }
        onSuspend={ onSuspend }
        onRelabel={ onRelabel }
        onInfo={ info }
      />
    );
  }

  public async fetchMoreAuditedJobs() {
    const { auditedJobsPage, completedAuditedJobs } = this.state;
  
    try {
      const nextPage = auditedJobsPage + 1;
      const limit = 5; // Number of jobs to fetch per page
      const newJobs = await this.props.client.getAuditedJobs(nextPage * limit, limit);
  
      this.setState({
        completedAuditedJobs: [...completedAuditedJobs, ...newJobs],
        auditedJobsPage: nextPage,
        maybeHasMoreJobs: newJobs.length === limit
      });
    } catch (error) {
      console.error('Error fetching more audited jobs:', error);
    }
  }

  public async setJobShow(evt: React.ChangeEvent<HTMLInputElement>) {
    const jobShow = evt.currentTarget.value;
  
    this.setState({ jobShow });
  
    if (jobShow === 'audited') {
      try {
        const limit = 5; // Number of jobs to fetch per page
        const auditedJobs = await this.props.client.getAuditedJobs(0, limit);

        this.setState({
          completedAuditedJobs: auditedJobs,
          auditedJobsPage: 0,
          maybeHasMoreJobs: auditedJobs.length === limit
        });
      } catch (error) {
        console.error('Error fetching completed audited jobs:', error);
      }
    }
  }

  public async componentDidMount() {
    if (this.props.client.getClearVSCodeDbOnLogout() && !localStorage.getItem('vscodeDataLoaded')) {
      this.props.client.loadVSCodeState();
    }
    if (this.props.client.getClearPositronDbOnLogout() && !localStorage.getItem('positronDataLoaded')) {
      this.props.client.loadPositronState();
    }

    // Fetch completed audited jobs
    try {
      const auditedJobs = await this.props.client.getAuditedJobs();
      this.setState({ completedAuditedJobs: auditedJobs });
    } catch (error) {
      console.error('Error fetching completed audited jobs:', error);
    }
  }

  public render() {
    const model = this.props.display.model;

    // we want to be very sure that this specific error is what's going on and
    // typescript is super picky
    let errorMessage = '';
    if (
      !!model.jobs_error &&
         !!model.jobs_error.error &&
         !!model.jobs_error.error.error &&
         !!model.jobs_error.error.error.message
    ) {
      errorMessage = model.jobs_error.error.error.message;
    }

    // if the launcher is configured to be off but we can't connect, that's ok
    // this is a special case for the limited information in our model
    const enabled =
         model.jobs_error === null ||
         (!model.launcher_sessions && errorMessage === 'Connection refused');

    // in launcher mode, only enable click-to-open for published content if we have a live session
    const projectMap = new Map<string, IRecentProject>(model.projects.map(project => [ project.id, project ]));
    const publishedElement = (pub: IPublishRecord, kind: string) => {
      const project = pub.projectId ? projectMap.get(pub.projectId) : undefined;
      const onNavigate = project ? () => this.launchProjectSession(project) : undefined;
      return <Published 
        kind={ kind }
        record={ pub } 
        key={ pub.appPath }
        onNavigate={ onNavigate }
      />;
    };
    const publishedApps = model.published_apps.map(pub => publishedElement(pub, 'app'));
    const publishedReports = model.published_reports.map(pub => publishedElement(pub, 'report'));

    const reload = () => {
      window.location.reload();
    };

    const errorHeadline = enabled ? (
      <span>
        <strong>Error connecting to launcher.</strong> Sessions still online. Contact your
            administrator for help.
      </span>
    ) : (
      <span>
        <strong>Launcher information unavailable.</strong> Sessions cannot be started or joined. Contact your
            administrator for help.
      </span>
    );

    const modelJobsErrors =
         model.jobs_error == null ? null : (
           <div 
             className="job-error alert alert-warning" 
             role="alert" 
             tabIndex={ 0 }
             aria-describedby="job-error-details"
           >
             <span className="bi-exclamation-triangle-fill" style={ { color: 'black' } } />
               &nbsp;&nbsp;
             { errorHeadline }
             <div className="error-actions">
               <button id="jobsErrorRetryBtn" onClick={ reload }>
                 Retry
               </button>
                  &nbsp;
               <button
                 id="jobsErrorDetailsBtn"
                 onClick={ () => {
                   this.setState({ errorExpanded: !this.state.errorExpanded });
                 } }
                 aria-controls="job-error-details"
                 aria-expanded={ this.state.errorExpanded }
               >
                 Error Details
               </button>
             </div>
             <div 
               id="job-error-details"
               className={ `collapse error-details${this.state.errorExpanded ? ' show' : ''}` } 
             >
               <strong>{ model.jobs_error.error.message }</strong> ({ model.jobs_error.error.code })
               { model.jobs_error.error.error && (
                 <div>
                   <p style={ { margin: '10px 0 10px 0' } }>
                     { model.jobs_error.error.error.message }
                   </p>
                   { model.jobs_error.error.error.location && (
                     <code>{ model.jobs_error.error.error.location }</code>
                   ) }
                 </div>
               ) }
             </div>
           </div>
         );

    const launchEmptyLambda = () => this.launchEmptySession();
    const sessionIDs = this.getSessionIDs();
    const suspendAllLambda = () => this.suspendSessions(sessionIDs);
    const shutdownAllLambda = () => this.shutdownSessions(sessionIDs);

    const sessionsEls = this.state.sessions.map(session => this.getSessionComponent(session));

    if (sessionsEls.length < 1) {
      sessionsEls.push(
        <div key="no-sessions" className="visuallyHidden" role="listitem">No sessions</div>
      );
      sessionsEls.push(
        <div aria-hidden="true" key="new-session" onClick={ launchEmptyLambda }>
          <SessionTutorial />
        </div>
      );
    }

    const publishedBlock =
         model.has_published || model.has_reports ? (
           <div id="publishedList" className="section extraMarginBottom">
             <div className="sectionTitle small flex">
               <div id="publishedListTitle" role="heading" aria-level={ 2 }>
                 Recently Published
               </div>
             </div>
             <div role="list" aria-labelledby="publishedListTitle">
               { publishedApps }
               { publishedReports }
             </div>
           </div>
         ) : null;

    const footer = (
      <div id="rStudioFooter" className="band" role="contentinfo">
        <div className="bandContent verticalPadding">
          <div id="versionInfo">
             Posit Workbench { model.version }, &ldquo;{ model.release_name }&rdquo; (
            { model.short_commit }){ model.debug_build && <span> - DEBUG</span> }
          </div>
          <div id="logos">
            <div id="copyright">
               &copy; 2009 &ndash; { model.copyright_year } &nbsp;
              <a href="https://www.rstudio.com" target="_blank" rel="noopener noreferrer">
                 Posit Software, PBC
              </a>
            </div>
          </div>
        </div>
      </div>
    );

    // resume session after UI has rendered, if specified
    if (this.props.resumeSession && !this.sessionShown) {
      const session = this.props.display.model.sessions.find(
        s => s.id === this.props.resumeSession
      );
      if (typeof session !== 'undefined') {
        setTimeout(() => this.navigateSession(session), 500);
      } else {
        // no such session exists (it is not suspended or killed), but we were told to resume the session
        // this can happen if the user attempts to jump directly to a session link - in this case,
        // attempt to launch a new session
        const project =
               this.props.display.model.projects.find(
                 p => p.id === this.props.projectId || p.original_id === this.props.projectId
               ) || null;
        setTimeout(() => this.launchProjectSession(project), 500);
      }
      this.sessionShown = true;
    }

    return (
      <div id="main">
        <HomepageHeader model={ model } client={ this.props.client }/>
        { /* Container styling */ }
        <div id="rstudio-body" className="band">
          <div className="bandContent mainPage dontPadExtra">
            { modelJobsErrors }
            <div className="splitColumns withMobileMargins" role="main">
              <div className="visuallyHidden" role="heading" aria-level={ 1 }>
                 Posit Workbench Home
              </div>
              { /* Left column */ }
              <div className="column50">
                { /* Sessions  */ }
                <div id="sessionsList" className="section extraMarginBottom">
                  <SessionsTitle
                    enabled={ enabled }
                    model={ model }
                    onLaunchSession={ launchEmptyLambda }
                    onSuspendAll={ suspendAllLambda }
                    onShutdownAll={ shutdownAllLambda }
                  />
                  <div role="list" aria-labelledby="sessionsListTitle">
                    { sessionsEls }
                  </div>
                  { model.remaining_sessions <= 0 && (
                    <span>You have reached the maximum allowed number of sessions.</span>
                  ) }
                </div>
              </div>

              { /* Right column */ }
              <div className="column40">
                <HomepageJobs 
                  model={ model } 
                  jobShow={ this.state.jobShow }
                  onSetJobShow={ this.setJobShow }
                  completedAuditedJobs={ this.state.completedAuditedJobs }
                  fetchMoreAuditedJobs={ () => this.fetchMoreAuditedJobs() }
                  maybeHasMoreJobs={ this.state.maybeHasMoreJobs }
                />
                <HomepageProjects
                  model={ model }
                  enabled={ enabled }
                  onNavigateProject={ project => { this.launchProjectSession(project); } }
                />
                { /* Recently published  */ }
                { publishedBlock }
              </div>

              <div id="dialogHost" />
            </div>
          </div>
        </div>

        { footer }
        <LauncherDialog { ...this.state.launcherDialogProps } />
        <SessionInfo { ...this.state.sessionInfoProps } />
        <Modal { ...this.state.modalProps } />
        <Alerts />
      </div>
    );
  }

  public launchEmptySession() {
    this.launchProjectSession(null);
  }

  public relabelSession(session: ISessionMap) {
    const dismiss = (accepted: boolean, checked: boolean, prompt: string) => {
      checked;

      // ignore if canceled
      this.setState({ modalProps: { ...modalProps, visible: false } });
      if (!accepted) {
        return;
      }

      this.execRemoteRelabelSession(session.id, prompt);
    };

    // create and show confirmation dialog
    const modalProps: IModalProps = {
      acceptText: 'Set New Name',
      cancellable: true,
      checkbox: '',
      contents: '',
      input: session.label,
      onDismiss: dismiss,
      prompt: 'New Session Name',
      title: 'Rename Session',
      visible: true
    };
    this.relabelDialog(modalProps);
    return;
  }

  public suspendSessions(sessions: ISessionMap[]) {
    const action = 'Suspend Session' + (sessions.length > 1 ? 's' : '');
    this.performSessionOperation('suspend', 'suspend', action, '', sessions);
    return;
  }

  public shutdownSessions(sessions: ISessionMap[]) {
    const action = 'Quit Session' + (sessions.length > 1 ? 's' : '');
    this.performSessionOperation('shutdown', 'quit', action, OpenFilesWarning, sessions);
    return;
  }

  public performSessionOperation(
    operation: string,
    verb: string,
    title: string,
    confirmation: string,
    sessions: ISessionMap[]
  ) {
    if (sessions.length === 0) {
      return;
    }

    // callback when dialog is dismissed
    const dismiss = (accepted: boolean, checked: boolean) => {
      // ignore if canceled
      this.setState({ modalProps: { ...modalProps, visible: false } });
      if (!accepted) {
        return;
      }

      // if we're killing we don't need to split non-R sessions
      if (operation === 'kill' || (operation === 'shutdown' && checked)) {
        operation = 'kill';
        this.execRemoteSessionOp(
          operation,
          verb,
          sessions.map(s => s.id)
        );
        return;
      }

      // be explicit for each type of operation so there are no unhappy accidents
      if (operation === 'shutdown') {
        this.execRemoteSessionOp(
          operation,
          verb,
          sessions.map(s => s.id)
        );
      } else if (operation === 'suspend') {
        // check to see if all the sessions passed in are suspended, if so, do nothing
        sessions = sessions.filter(s => s.isR);
        let allSuspended = true;
        sessions.forEach(session => {
          if (session.status.name !== 'Suspended') {
            allSuspended = false;
          }
        });
        if (allSuspended) {
          return;
        }

        this.execRemoteSessionOp(
          operation,
          verb,
          sessions.map(s => s.id)
        );
      }
    };

    // create and show confirmation dialog
    const modalProps: IModalProps = {
      acceptText: title,
      cancellable: true,
      checkbox: '',
      contents: 'Are you sure you want to ' + verb + ' the session(s)? ' + confirmation,
      input: '',
      onDismiss: dismiss,
      prompt: '',
      title: title
    };

    this.confirmDialog(modalProps);
    return;
  }

  public execRemoteRelabelSession(id: string, label: string) {
    this.props.client.relabelSession(
      id,
      label,
      () => { return; },
      (error: string) => {
        alertError('Relabel Warning', `Could not label the session. \n${error}`);
      }
    );
  }

  public execRemoteSessionOp(operation: string, verb: string, ids: string[]) {
    this.props.client.performSessionOp(
      operation,
      ids,
      () => { return; },
      (error: string) => {
        const verbFormal = verb[0].toUpperCase + verb.slice(1).toLowerCase();
        alertError(`${verbFormal} Warning`, `Could not ${verb} the session(s). \n${error}`);
      }
    );
  }

  public relabelDialog(props: IModalProps) {
    this.setState({ modalProps: { ...props, visible: true } });
  }

  public confirmDialog(props: IModalProps) {
    this.setState({ modalProps: { ...props, visible: true } });
  }

  private getIsRSession(session: ISession): boolean {
    return !session.workbench || session.workbench === RStudio;
  }

  private navigateSession(session: ISession, newTab = true): void {
    // In the case of RStudio Pro sessions we need to check whether
    // the session needs to be resumed
    if (session.workbench === RStudio && this.props.display.model.launcher_sessions) {
      // this is all launcher-specific behavior
      this.props.client.isSessionJobActive(
        session,
        (result: boolean) => {
          if (!result) {
            // No job running; we will need to start a new job to resume the session. Prompt for
            // the launch parameters for the new job.
            let verb = 'Resume';
            if (session.running || [ 'cancelled', 'killed', 'failed', 'finished' ].includes(session.activity_state)) {
              // ... but if the session thinks it's running, we're actually doing a restore.
              verb = 'Restore';
            }
            this.setState({ launcherDialogProps: {
              ...this.state.launcherDialogProps,
              title: `${verb} ${session.display_name}`,
              workbenches: [ session.workbench ],
              workbench: session.workbench,
              defaultNames: [ session.display_name ],
              session: session,
              visible: true 
            } });
          } else if (session.url) {
            // open the session otherwise 
            this.props.client.markNewSessionUsed(session.id);
            navigate(session.url, newTab);
          }
        },
        (error: string) => {
          alertError('Session Navigation Warning', error);
        }
      );
    } else if (session.url) {
      // non-launcher sessions don't have a "resume" function, so just
      // navigate directly to the url. This includes VSCode and Jupyter
      this.props.client.markNewSessionUsed(session.id);
      navigate(session.url, newTab);
    } else if (!session.url) {
      alertError('Session Navigation Error', `Session "${session.display_name}" does not have a url.`);
    }
  }

  private showSessionInfo(session: ISession, job?: IJob) {
    this.setState({ sessionInfoProps: { 
      ...this.state.sessionInfoProps,
      visible: true,
      session,
      job
    } });
  }

  private workbenchesForProject(project: IRecentProject): string[] {
    //if (project.workbenches)
    //  return project.workbenches;

    const model = this.props.display.model;
    let res: string[];
    // Can't open a VS Code workspace with RStudio
    if (project.workspace) {
       res = model.workbenches.filter(workbench => [Positron, VSCode].includes(workbench));
       return res;
    }
    res = model.workbenches.filter(workbench => [RStudio, Positron, VSCode].includes(workbench));
    if (project.last_editor)
    {
      const index = res.indexOf(project.last_editor);
      if (index > -1) {
        res.splice(index, 1);
        res.unshift(project.last_editor);
      }
    }
    return res;
  }

  /**
    * Launches new session for the given project, or a new non-project session if the given project
    * is null.
    */
  private launchProjectSession(project: IRecentProject | null) {
    const model = this.props.display.model;

    // Infer ID and working directory for project
    let projectId = model.empty_project_id;
    let workingDir = '~';
    if (project !== null) {
      projectId = project.id;
      workingDir = project.path;
    }

    if (model.launcher_sessions) {
      // We're using the launcher, so open the dialog
      const workbenches = project ? this.workbenchesForProject(project) : model.workbenches;
      const defaultNames = this.props.display.newSessionName(projectId, workbenches);
      this.setState({
        launcherDialogProps: { 
          ...this.state.launcherDialogProps,
          title: `New${project ? ' Project ' : ' '}Session`,
          workbenches,
          defaultNames,
          project: project ? project : undefined,
          session: undefined,
          visible: true 
        }
      });
    } else {
      // We aren't using the launcher for sessions, so allocate a new session URL and navigate
      // there directly
      this.props.client.newSessionUrl(
        {
          launch_parameters: null,
          project_id: projectId,
          workbench: RStudio, // external workbench sessions require the launcher
          working_directory: workingDir,
          workspace: null
        },
        (newSession: INewSession) => {
          window.location.assign(newSession.url);
        }
      );
    }
  }
}
