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
} from './client/Interface';
import React from 'react';
import DisplayModel from './client/DisplayModel';
import Job from './jobs/Job';
import LaunchModal from './launcher/LaunchModal';
import SessionInfo, { ISessionInfoProps } from './session/SessionInfo';
import Modal, { IModalProps } from './comps/Modal';
import HomepageClient, { 
  LoadModelEvent,
  FoundAbnormalExitsEvent,
  SetPendingAutoJoinEvent,
  ServerDisconnectEvent
} from './client/HomepageClient';
import Project from './Project';
import ProjectTutorial from './ProjectTutorial';
import Published from './Published';
import Session from './session/Session';
import SessionTutorial from './session/SessionTutorial';
import alert, { Alerts, dismissAlert, error as alertError } from './alerts/Alerts';
import ThemeControl from './comps/ThemeControl';
import { DEVELOPMENT } from './dev_switch';
import { showAbnormalExitsAlert } from './alerts/AbnormalExits';
import { showAutoJoinAlert } from './alerts/AutoJoinSession';
import { ISessionState, sessionStatus } from './client/Status';
import { navigate } from './client/Navigation';
import { showServerDisconnectAlert } from './alerts/ServerDisconnectAlert';
import { RStudio } from './client/Workbenches';
import WorkbenchIcon from './comps/WorkbenchIcon';

interface IHomepageProps {
   display: DisplayModel;
   remote: HomepageClient;
   resumeSession: string | null;
   projectId: string | null;
}

interface IHomepageState {
   jobShow: string;
   suspending: JSONPrimitive;
   modalProps: IModalProps;
   sessions: ISession[];
   sessionInfoProps: ISessionInfoProps;
   errorExpanded: boolean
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

function onError(error: string) {
  alertError('Warning', error);
}

let onEscape: (evt: KeyboardEvent) => void;

/**
 * The Homepage class is the top-level component housing state from the server, and maintains lists
 * of each collection (sessions, projects, etc).
 */
export default class Homepage extends React.Component<IHomepageProps, IHomepageState> {
   private launchModal = React.createRef<LaunchModal>();
   private csrf = React.createRef<HTMLInputElement>();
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
       suspending: {},
       modalProps: {},
       sessions: props.display.model.sessions,
       sessionInfoProps: { 
         remote: props.remote,
         onDismiss: () => {
           this.setState({ sessionInfoProps: { ...this.state.sessionInfoProps, visible: false } });
         }
       },
       errorExpanded: false
     };

     props.remote.onError = (error: string) => {
       alertError('Warning', error);
     };

     props.remote.addEventListener('load-model', evt => {
       const sessions = (evt as LoadModelEvent).model.sessions;
       const sortedSessions = sessions.sort((x, y) => {
         return new Date(y.created).valueOf() - new Date(x.created).valueOf();
       });
       this.setState({ sessions: sortedSessions });
       if (this.state.sessionInfoProps.visible &&
         // hide the info modal if the session is eliminated from the model
         !sessions.find(session => session.id === this.state.sessionInfoProps.session?.id)) {
         this.setState({ sessionInfoProps: { ...this.state.sessionInfoProps, visible: false } });
       }
     });

     props.remote.addEventListener('found-abnormal-exits', evt => {
       const jobs = (evt as FoundAbnormalExitsEvent).jobs;
       showAbnormalExitsAlert(this.props.remote, jobs);
     });

     props.remote.addEventListener('set-pending-auto-join', evt => {
       const newSession = (evt as SetPendingAutoJoinEvent).newSession;
       showAutoJoinAlert(this.props.remote, newSession);

       // remove old listener if it exists
       window.removeEventListener('keyup', onEscape);

       // add an escape key handler to the window
       onEscape = (evt: KeyboardEvent) => {
         if (evt.key === 'Escape') {
           evt.stopPropagation();
           window.removeEventListener('keyup', onEscape);
           this.props.remote.setPendingAutoJoin();
         }
       };

       window.addEventListener('keyup', onEscape);

     });

     props.remote.addEventListener('server-disconnect', evt => {
       const severe = (evt as ServerDisconnectEvent).severe;
       showServerDisconnectAlert(this.props.remote, severe);
     });

     props.remote.addEventListener('server-reconnect', () => {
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
     const lastUserAction = this.props.remote.getLastUserAction(session.id);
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
         remote={ this.props.remote }
         launcher={ model.launcher_sessions }
         onQuit={ quit }
         onNavigate={ nav }
         onSuspend={ onSuspend }
         onRelabel={ onRelabel }
         onInfo={ info }
       />
     );
   }

   public setJobShow(evt: React.ChangeEvent<HTMLInputElement>) {
     this.setState({
       jobShow: evt.currentTarget.value
     });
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

     // if the the launcher is configured to be off but we can't connect, that's ok
     // this is a special case for the limited information in our model
     const enabled =
         model.jobs_error === null ||
         (!model.launcher_sessions && errorMessage === 'Connection refused');

     const projects = model.projects.map((p: IRecentProject): JSX.Element => {
       const navProj = () => this.navigateProject(p);
       return <Project project={ p } key={ p.id } onNavigate={ navProj } />;
     });

     const sortedActiveJobs = model.active_jobs.sort((a, b) => {
       return new Date(b.submissionTime).getTime() - new Date(a.submissionTime).getTime();
     });
     const activeJobs = sortedActiveJobs.map(job => {
       return <Job job={ job } key={ job.id } />;
     });

     const sortedCompletedJob = model.completed_jobs.sort((a, b) => {
       return new Date(b.submissionTime).getTime() - new Date(a.submissionTime).getTime();
     });
     const completedJobs = sortedCompletedJob.map(job => {
       return <Job job={ job } key={ job.id } />;
     });

     // in launcher mode, only enable click-to-open for published content if we have a live session
     const enableOpen = model.has_sessions || !model.launcher_sessions;
     const publishedApps = model.published_apps.map((p: IPublishRecord): JSX.Element => {
       return <Published kind="app" enable={ enableOpen } record={ p } key={ p.appPath } />;
     });
     const publishedReports = model.published_reports.map((p: IPublishRecord): JSX.Element => {
       return <Published kind="report" enable={ enableOpen } record={ p } key={ p.appPath } />;
     });

     const reload = () => {
       window.location.reload();
     };

     const downloadModelContents = this.props.remote.downloadModelContents.bind(this.props.remote);

     const rStudioHeader = (
       <div id="rStudioHeader" role="banner">
         <div className="band">
           <div className="innards bandContent">
             <WorkbenchIcon/>
             <div id="rightSideContainer">
               <div className="flexCenter">
                 { !!DEVELOPMENT ? <a onClick={ downloadModelContents }>DEVELOPMENT</a> : null }
                 <div id="currentUser">
                   <div className="user">
                     <div className="userName">{ model.username }</div>
                   </div>
                 </div>

                 <div className="menu">
                   <div className="menuItems">
                     <div className="menuItem">
                       <form method="post" action="../../../auth-sign-out">
                         <input type="hidden" name="rs-csrf-token" ref={ this.csrf } />
                         <input
                           id="signOutBtn"
                           className="menuItem"
                           type="submit"
                           value="Sign Out"
                         />
                       </form>
                     </div>
                     <div className="menuItem">
                       <ThemeControl />
                     </div>
                   </div>
                 </div>
               </div>
             </div>
           </div>
         </div>
       </div>
     );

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

     const sessionsTitleButtons = enabled ? (
       <div className="actionBar inline showTitles">
         { model.remaining_sessions > 0 && (
           <button
             id="newSessionBtn"
             className="action emphasize"
             type="button"
             aria-labelledby="newSessionBtnLabel"
             onClick={ launchEmptyLambda }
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
               onClick={ suspendAllLambda }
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
               onClick={ shutdownAllLambda }
               style={ { padding: 0 } }
             >
               <span className="infoIcon bi-power"></span>
               <span id="quitAllBtnLabel" className="actionTitle">Quit All</span>
             </button>
           </div>
         ) }
       </div>
     ) : null;

     const sessionsTitle = (
       <div className="sectionTitle flex">
         <div id="sessionsListTitle" role="heading" aria-level={ 2 }>
           Sessions
         </div>
         { sessionsTitleButtons }
       </div>
     );

     const sessionsEls = this.state.sessions.map(session => this.getSessionComponent(session));

     if (sessionsEls.length < 1) {
       sessionsEls.push(
         <div key="new-session" onClick={ launchEmptyLambda }>
           <SessionTutorial />
         </div>
       );
     }

     const jobsTitle = (
       <div className="flexSpaceBetween flexAlignBaseline">
         <div className="sectionTitle flex">
           <div id="jobsRadioGroupLabel" role="heading" aria-level={ 2 }>
             Workbench Jobs
           </div>
         </div>
         <div role="radiogroup" aria-labelledby="jobsRadioGroupLabel">
           <input
             id="currentJobsRadio"
             className="jobsRadioInput"
             type="radio"
             name="jobsradio"
             value="current"
             onChange={ this.setJobShow }
             checked={ this.state.jobShow === 'current' }
           />
           <label
             id="currentJobsRadioLabel"
             className="jobsRadioLabel"
             htmlFor="currentJobsRadio"
           >
             Current
           </label>
           <input
             id="completedJobsRadio"
             className="jobsRadioInput"
             type="radio"
             name="jobsradio"
             value="completed"
             onChange={ this.setJobShow }
             checked={ this.state.jobShow === 'completed' }
           />
           <label
             id="completedJobsRadioLabel"
             className="jobsRadioInput"
             htmlFor="completedJobsRadio"
           >
             Completed
           </label>
         </div>
       </div>
     );

     const jobsElem =
         this.state.jobShow === 'current' ? (
           <div role="list" aria-labelledby="jobsRadioGroupLabel">
             { activeJobs }
           </div>
         ) : (
           <div role="list" aria-labelledby="jobsRadioGroupLabel">
             { completedJobs }
           </div>
         );

     const jobsBlock =
         model.has_active_jobs || model.has_completed_jobs ? (
           <div id="jobsList" className="section extraMarginBottom">
             { jobsTitle }
             { jobsElem }
           </div>
         ) : null;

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

     const projectsTitleButtons =
         !model.launcher_sessions && enabled ? (
           <div className="actionBar inline showTitles">
             <button id="newProjectBtn" className="action newProject emphasize" type="button">
               <a className="actionTitle" href={ model.new_project_url }>
                 New Project
               </a>
             </button>
             <button id="openProjectBtn" className="action openProject" type="button">
               <a className="actionTitle" href={ model.open_project_url }>
                 Open Project
               </a>
             </button>
           </div>
         ) : null;

     const projectsTitle = (
       <div className="sectionTitle flex">
         <div id="projectsListTitle" role="heading" aria-level={ 2 }>
           Projects
         </div>
         { projectsTitleButtons }
       </div>
     );

     if (projects.length < 1 && !this.props.display.model.launcher_sessions) {
       const newProjectLambda = () => { navigate(model.new_project_url); };
       projects.push(
         <a key="new-project" href="#" onClick={ newProjectLambda }>
           <ProjectTutorial />
         </a>
       );
     }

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
         { rStudioHeader }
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
                   { sessionsTitle }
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
                 { /* Jobs  */ }
                 { jobsBlock }

                 { /* Projects  */ }
                 <div id="projectsList" className="section extraMarginBottom ">
                   { projectsTitle }
                   <div role="list" aria-labelledby="projectsListTitle">
                     { projects }
                   </div>
                 </div>

                 { /* Recently published  */ }
                 { publishedBlock }
               </div>

               <div id="dialogHost" />
             </div>
           </div>
         </div>

         { footer }
         <LaunchModal
           remote={ this.props.remote }
           display={ this.props.display }
           ref={ this.launchModal }
           hideCancel={ false }
           forceNav={ false }
           onError={ onError }
         />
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

       const nonRSessions = sessions.filter(s => !s.isR);
       sessions = sessions.filter(s => s.isR);

       // be explicit for each type of operation so there are no unhappy accidents
       if (operation === 'shutdown') {
         this.execRemoteSessionOp(
           operation,
           verb,
           sessions.map(s => s.id)
         );
         this.execRemoteSessionOp(
           'kill',
           'kill',
           nonRSessions.map(s => s.id)
         );
       } else if (operation === 'suspend') {
         // check to see if all the sessions passed in are suspended, if so, do nothing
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
     if (operation === 'shutdown') {
       modalProps.checkbox = 'Force Quit (kills all child processes)';
     }

     this.confirmDialog(modalProps);
     return;
   }

   public execRemoteRelabelSession(id: string, label: string) {
     this.props.remote.relabelSession(
       id,
       label,
       () => { return; },
       (error: string) => {
         alertError('Relabel Warning', `Could not label the session. \n${error}`);
       }
     );
   }

   public execRemoteSessionOp(operation: string, verb: string, ids: string[]) {
     this.props.remote.performSessionOp(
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

   public componentDidMount() {
     // After attaching to the DOM, ensure we attach the CSRF token cookie.
     if (this.csrf.current !== null) {
       this.csrf.current.value = this.props.remote.getCsrfToken();
     }
   }

   private getIsRSession(session: ISession): boolean {
     return !session.workbench || session.workbench === RStudio;
   }

   private navigateSession(session: ISession, newTab = true): void {
     // In the case of RStudio Pro sessions we need to check whether
     // the session needs to be resumed
     if (session.workbench === RStudio && this.props.display.model.launcher_sessions) {
       // this is all launcher-specific behavior
       this.props.remote.isSessionJobActive(
         session,
         (result: boolean) => {
           if (!result) {
             // No job running; we will need to start a new job to resume the session. Prompt for
             // the launch parameters for the new job.
             this.launchModal?.current?.resumeSession(session);
           } else if (session.url) {
             // open the session otherwise 
             this.props.remote.markNewSessionUsed(session.id);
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
       this.props.remote.markNewSessionUsed(session.id);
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

   private navigateProject(project: IRecentProject): void {
     this.launchProjectSession(project);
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
       if (this.launchModal.current === null) {
         return;
       }
       const workbenches = project ? (project.workbenches || [ RStudio ]) : model.workbenches;
       this.launchModal.current.launchProjectSession(
         project,
         this.props.display.newSessionName(projectId, workbenches),
         workbenches
       );
     } else {
       // We aren't using the launcher for sessions, so allocate a new session URL and navigate
       // there directly
       this.props.remote.newSessionUrl(
         {
           launch_parameters: null,
           project_id: projectId,
           workbench: RStudio, // external workbench sessions require the launcher
           working_directory: workingDir
         },
         (newSession: INewSession) => {
           window.location.assign(newSession.url);
         }
       );
     }
   }
}
