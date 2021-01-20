/*
 * Homepage.tsx
 *
 * Copyright (C) 2021 by RStudio, PBC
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

import * as React from 'react';
import * as ReactDOM from 'react-dom';
import CSSLoader from './CSSLoader';
import DisplayModel from "./DisplayModel"
import Job from './Job';
import LaunchModal from './LaunchModal';
import Modal from './Modal';
import { IModalProps } from './Modal';
import Model from './Model';
import Project from './Project';
import ProjectTutorial from './ProjectTutorial';
import Published from './Published';
import Session from './Session';
import SessionTutorial from './SessionTutorial';

interface IHomepageProps {
  display: DisplayModel;
  remote: Model;
  transitioning: string[];
  onTransition: (sessionIds: string[]) => void;
  resumeSession: string | null;
  projectId : string | null;
}

interface IHomepageState {
  jobShow: string;
  suspending: object;
}

interface ISessionMap {
  id: string;
  isR: boolean;
  status: string;
  label: string;
}

const OpenFilesWarning = 
  "All of the open files in the sessions will be closed without saving " +
  "and, if applicable, any global environment data will be lost.";

const suspendDebounceMills = 45 * 1000; // debounce suspending session states

/**
 * The Homepage class is the top-level component housing state from the server, and maintains lists
 * of each collection (sessions, projects, etc).
 */
export default class Homepage extends React.Component <IHomepageProps, IHomepageState> {
  private launchModal: React.RefObject<LaunchModal>;
  private csrf: React.RefObject<HTMLInputElement>;
  private sessionIDs: ISessionMap[];
  private sessionShown: boolean = false;

  constructor(props: IHomepageProps) {
    super(props);

    this.csrf        = React.createRef<HTMLInputElement>();
    this.launchModal = React.createRef<LaunchModal>();

    this.setJobShow = this.setJobShow.bind(this);

    // suspending tracks when we started suspending certain jobs
    // to easily debounce strange states caused by launcher polling
    // inaccuracies
    this.state = {
      jobShow: 'current',
      suspending: {}
    };
  }

  public getSessionComponents() {
    this.sessionIDs = [];
    const that = this;
    const model = this.props.display.model;
    const sortedSessions = model.sessions.sort((x, y) => {
      return new Date(y.created).getTime() - new Date(x.created).getTime();
    });
    return sortedSessions.map((s: ISessionFormatted):JSX.Element => {
      const now = new Date().getTime();
      const suspending = !!this.state.suspending[s.id] && this.state.suspending[s.id] > now;
      const sessionID = {
        "id": s.id, 
        "isR": this.getIsRSession(s), 
        "label": s.label,
        "status": Session.sessionStatus(model.launcher_sessions, s, suspending),
      };
      this.sessionIDs.push(sessionID);
      const transitioning = that.props.transitioning.findIndex((c) => c === s.id) >= 0;
      const onRelabel = () => that.relabelSession(sessionID);
      const onSuspend = () => that.suspendSessions([sessionID]);
      const quit = () => that.shutdownSessions([sessionID]);
      const nav = () => that.navigateSession(s);
      return (
        <Session session={s} key={s.id} transitioning={transitioning}
          suspending={suspending}
          remote={this.props.remote}
          launcher={model.launcher_sessions}
          onQuit={quit} onNavigate={nav}
          onSuspend={onSuspend} onRelabel={onRelabel}
        />
      )
    });
  }

  public setJobShow(e:any) {
    if (e.target.value === this.state.jobShow) {
      return;
    }

    this.setState({
      jobShow: e.target.value
    });
  }

  public render() {
    const that = this;
    const model = that.props.display.model;

    // we want to be very sure that this specific error is what's going on and
    // typescript is super picky
    let errorMessage = "";
    if (!!model.jobs_error && 
        !!model.jobs_error.error && 
        !!model.jobs_error.error.error && 
        !!model.jobs_error.error.error.message) {
      errorMessage = model.jobs_error.error.error.message;
    }

    // if the the launcher is configured to be off but we can't connect, that's ok
    // this is a special case for the limited information in our model
    const enabled = model.jobs_error === null || 
      (!model.launcher_sessions && errorMessage === "Connection refused");

    const projects = model.projects.map((p: IRecentProject):JSX.Element => {
      const navProj = () => that.navigateProject(p);
      return (<Project project={p} key={p.id} onNavigate={navProj} />);
    });

    const sortedActiveJobs = model.active_jobs.sort((x, y) => {
    return new Date(y.submissionTime).getTime() - new Date(x.submissionTime).getTime();
    });
    const activeJobs = sortedActiveJobs.map((j: IJob):JSX.Element => {
      return (<Job job={j} key={j.id} />);
    });

    const sortedCompletedJob = model.completed_jobs.sort((x, y) => {
    return new Date(y.submissionTime).getTime() - new Date(x.submissionTime).getTime();
    });
    const completedJobs = sortedCompletedJob.map((j: IJob):JSX.Element => {
      return (<Job job={j} key={j.id} />);
    });

    // in launcher mode, only enable click-to-open for published content if we have a live session
    const enableOpen = (model.has_sessions || !model.launcher_sessions);
    const publishedApps = model.published_apps.map((p: IPublishRecord):JSX.Element => {
      return (
        <Published kind="app" enable={enableOpen} record={p} key={p.appPath}/>
      );
    });
    const publishedReports = model.published_reports.map((p: IPublishRecord):JSX.Element => {
      return (
        <Published kind="report" enable={enableOpen} record={p} key={p.appPath}/>
      );
    });

    const reload = () => {
      window.location.reload();
    }

    const rStudioHeader = (
      <div id="rStudioHeader" role="banner">
        <CSSLoader />
        <div className="band">
          <div className="innards bandContent">

            <div id="logoContainer">
              <span className="productLogo" />
            </div>

            <div id="rightSideContainer">

              <div className="flexCenter">
                <div id="currentUser">
                  <div className="user">
                    <div className="userName">{model.username}</div>
                  </div>
                </div>

                <div className="menu">
                  <div className="menuItems">
                    <div className="menuItem">
                      <form method="post" action="../../../auth-sign-out">
                        <input type="hidden" name="csrf-token" ref={this.csrf}/>
                        <input id="signOutBtn" className="menuItem" type="submit" value="Sign Out" />
                      </form>
                    </div>
                  </div>
                </div>
              </div>

            </div>

          </div>
        </div>
      </div>
    );

    const errorHeadline = enabled  ? (
      <span>
        <strong>Error connecting to launcher.</strong> Sessions still online. Contact your administrator for help.
      </span>
    ) : (
      <span>
        <strong>Job information unavailable.</strong> Sessions are read-only. Contact your administrator for help.
      </span>
    );

    const modelJobsErrors = model.jobs_error == null ? null : (
      <div className="job-error alert alert-warning" role="region">
        <span className="glyphicon glyphicon-warning-sign" />
        &nbsp;&nbsp;
        {errorHeadline}
        <div className="error-actions">
          <button id="jobsErrorRetryBtn" onClick={ reload }>Retry</button>
          &nbsp;
          <button id="jobsErrorDetailsBtn" data-toggle="collapse" data-target="#job-error-details">
          Error Details
          </button>
        </div>
        <div className="collapse error-details" id="job-error-details">
          <strong>{model.jobs_error.error.message}</strong> ({model.jobs_error.error.code})
          {model.jobs_error.error.error && 
            <div>
            <p style={{margin: '10px 0 10px 0'}}>{model.jobs_error.error.error.message}</p>
            { model.jobs_error.error.error.location &&  
              <code>{model.jobs_error.error.error.location}</code> }
            </div>
          }
        </div>
      </div>
    );

    const launchEmptyLambda = () => this.launchEmptySession();
    const suspendAllLambda = () => this.suspendSessions(this.sessionIDs);
    const shutdownAllLambda = () => this.shutdownSessions(this.sessionIDs);

    const sessionsTitleButtons = enabled ? (
      <div className="actionBar inline showTitles">
      {model.remaining_sessions > 0 &&
          <button id="newSessionBtn" className="action newSession emphasize" type="button" onClick={launchEmptyLambda}>
            <span className="actionTitle">New Session</span>
          </button>
      }
      {model.has_sessions &&
        <div style={{display: 'inline-block'}}>
          <button id="suspendAllBtn" className="action suspend" type="button" onClick={suspendAllLambda}>
            <span className="actionTitle">Suspend all</span>
          </button>
          <button id="quitAllBtn" className="action quit" type="button" onClick={shutdownAllLambda}>
            <span className="actionTitle">Quit all</span>
          </button>
        </div>
      }
      </div>
    ) : null;

    const sessionsTitle = (
      <div className="sectionTitle flex">
        <div id="sessionsListTitle" role="heading" aria-level={2}>Sessions</div>
        {sessionsTitleButtons}
      </div>
    );

    const sessionsElem = this.getSessionComponents();

    if (sessionsElem.length < 1) {
      sessionsElem.push( 
        <div onClick={launchEmptyLambda}>
          <SessionTutorial /> 
        </div>
      );
    }

    const jobsTitle = (
      <div className="flexSpaceBetween flexAlignBaseline">
        <div className="sectionTitle flex">
          <div id="jobsRadioGroupLabel" role="heading" aria-level={2}>Jobs</div>
        </div>
        <div role="radiogroup" aria-labelledby="jobsRadioGroupLabel">
          <input id="currentJobsRadio" className="jobsRadioInput" type="radio" name="jobsradio" value="current"
            onClick={this.setJobShow} checked={this.state.jobShow === "current"} />
          <label id="currentJobsRadioLabel" className="jobsRadioLabel" htmlFor="currentJobsRadio">Current</label>
          <input id="completedJobsRadio" className="jobsRadioInput" type="radio" name="jobsradio" value="completed"
            onClick={this.setJobShow} checked={this.state.jobShow === "completed"} />
          <label id="completedJobsRadioLabel" className="jobsRadioInput" htmlFor="completedJobsRadio">Completed</label>
        </div>
      </div>
    );

    const jobsElem = this.state.jobShow === "current" ? (
      <div role="list" aria-labelledby="jobsRadioGroupLabel">
        {activeJobs}
      </div>
    ) : (
      <div role="list" aria-labelledby="jobsRadioGroupLabel">
        {completedJobs}
      </div>
    );

    const jobsBlock = model.has_active_jobs || model.has_completed_jobs ? (
      <div id="jobsList" className="section extraMarginBottom">
        {jobsTitle}
        {jobsElem}
      </div>
    ) : null;

    const publishedBlock = model.has_published || model.has_reports ? (
      <div id="publishedList" className="section extraMarginBottom">
        <div className="sectionTitle small flex">
          <div id="publishedListTitle" role="heading" aria-level={2}>Recently Published</div>
        </div>
        <div role="list" aria-labelledby="publishedListTitle">
          {publishedApps}
          {publishedReports}
        </div>
      </div>
    ) : null;

    const projectsTitleButtons = !model.launcher_sessions && enabled ? (
      <div className="actionBar inline showTitles">
        <button id="newProjectBtn" className="action newProject emphasize" type="button">
          <a className="actionTitle" href={model.new_project_url}>New Project</a>
        </button>
        <button id="openProjectBtn" className="action openProject" type="button">
          <a className="actionTitle" href={model.open_project_url}>Open Project</a>
        </button>
      </div>
    ) : null;

    const projectsTitle = (
      <div className="sectionTitle small flex">
        <div id="projectsListTitle" role="heading" aria-level={2}>Projects</div>
        {projectsTitleButtons}
      </div>
    );

    if (projects.length < 1 && !this.props.display.model.launcher_sessions) {
      const newProjectLambda = () => window.location.href = model.new_project_url;
      projects.push( 
        <a href="#" onClick={newProjectLambda}>
          <ProjectTutorial  /> 
        </a>
      );
    }

    const footer = (
      <div id="rStudioFooter" className="band" role="contentinfo">
        <div className="bandContent verticalPadding">
          <div id="versionInfo">
            RStudio Workbench {model.version}, "{model.release_name}" ({model.short_commit})
            { model.debug_build && <span> - DEBUG</span> }
          </div>
          <div id="logos">
            <div id="copyright">
              &copy; 2009 &ndash; {model.copyright_year} &nbsp;
              <a href="https://www.rstudio.com" target="_blank" rel="noopener noreferrer">RStudio, PBC</a>
            </div>
          </div>
        </div>
      </div>
    );

    // resume session after UI has rendered, if specified
    if (this.props.resumeSession && !this.sessionShown) {
       const session = this.props.display.model.sessions.find(s => s.id === this.props.resumeSession);
       if (typeof session !== 'undefined') {
         const sessionCapture = session;
         setTimeout(() => this.navigateSession(sessionCapture), 500);
       } else {
          // no such session exists (it is not suspended or killed), but we were told to resume the session
          // this can happen if the user attempts to jump directly to a session link - in this case,
          // attempt to launch a new session
          const project = this.props.display.model.projects.find(p => p.id === this.props.projectId || p.original_id === this.props.projectId) || null;
          setTimeout(() => this.launchProjectSession(project), 500);
       }
       this.sessionShown = true;
    }

    return (
      <div id="main">

        {rStudioHeader}

        {/* Container styling */} 
        <div className="band pushFooter">
        <div className="bandContent mainPage dontPadExtra">
        {modelJobsErrors}
        <div className="splitColumns withMobileMargins" role="main">
           <div className="visuallyHidden" role="heading" aria-level={1}>RStudio Workbench Home</div>
          {/* Left column */}
          <div className="column50">
            {/* Sessions  */}
            <div id="sessionsList" className="section extraMarginBottom">
              {sessionsTitle}
              <div role="list" aria-labelledby="sessionsListTitle" >
                {sessionsElem}
              </div>
              {model.remaining_sessions <= 0 &&
              <span>
                You have reached the maximum allowed number of sessions.
              </span>
              }
            </div>
          </div>


          {/* Right column */}
          <div className="column40">
            {/* Jobs  */}
            {jobsBlock}

            {/* Projects  */}
            <div id="projectsList" className="section extraMarginBottom ">
              {projectsTitle}
               <div role="list" aria-labelledby="projectsListTitle" >
                {projects}
               </div>
            </div>

            {/* Recently published  */}
            {publishedBlock}
          </div>

          <div id="dialogHost" />

        </div>
        </div>
        </div>

        {footer}
        <LaunchModal remote={this.props.remote} display={this.props.display} ref={this.launchModal} hideCancel={false} forceNav={false}/>
      </div>
    );
  }

  public launchEmptySession() {
    this.launchProjectSession(null);
  }

  public relabelSession(session: ISessionMap) {
    const dismiss = (accepted: boolean, checked: boolean, prompt:string) => {
      // ignore if canceled
      if (!accepted) {
        return;
      }

      this.execRemoteRelabelSession(session.id, JSON.stringify({ label: prompt }));
    };

    // create and show confirmation dialog
    const modalProps:IModalProps = {
      "acceptText": "Set New Name",
      "cancellable": true,
      "checkbox": "",
      "contents": "",
      "input": session.label,
      "onDismiss": dismiss,
      "prompt": "New Session Name",
      "title": "Rename Session"
    };
    this.relabelDialog(modalProps);
    return;
  }

  public suspendSessions(sessions: ISessionMap[]) {
    const action = "Suspend Session" + (sessions.length > 1 ? "s" : "");
    this.performSessionOperation("suspend", "suspend", action, "", sessions);
    return;
  }

  public shutdownSessions(sessions: ISessionMap[]) {
    const action = "Quit Session" + (sessions.length > 1 ? "s" : "");
    this.performSessionOperation("shutdown", "quit", action, OpenFilesWarning, sessions);
    return;
  }

  public performSessionOperation(operation: string, verb: string, title: string, 
    confirmation: string, sessions: ISessionMap[]) {

    if (sessions.length === 0) {
      return;
    }

    // callback when dialog is dismissed
    const dismiss = (accepted: boolean, checked: boolean, input:string) => {
      // ignore if canceled
      if (!accepted) {
        return;
      }

      // if we're killing we don't need to split non-R sessions
      if (operation === "kill" || operation === "shutdown" && checked) {
        operation = "kill";
        this.execRemoteSessionOp(operation, verb, sessions.map((s) => s.id));
        return;
      }

      const otherSessions = sessions.filter((s) => !s.isR);
      sessions = sessions.filter((s) => s.isR);

      // be explicit for each type of operation so there are no unhappy accidents
      if (operation === "shutdown") {
        this.execRemoteSessionOp(operation, verb, sessions.map((s) => s.id));
        this.execRemoteSessionOp("kill", "kill", otherSessions.map((s) => s.id));
      } else if (operation === "suspend") {
        // check to see if all the sessions passed in are suspended, if so, do nothing
        let allSusp = true;
        sessions.forEach(s => {
          if (s.status !== "suspended") {
            allSusp = false;
          }
        });
        if (allSusp) {
          return;
        }

        this.execRemoteSessionOp(operation, verb, sessions.map((s) => s.id));
      }
    };

    // create and show confirmation dialog
    const modalProps:IModalProps = {
      "acceptText":  title,
      "cancellable": true,
      "checkbox": "",
      "contents": "Are you sure you want to " + verb + " the session(s)? " + confirmation,
      "input": "",
      "onDismiss": dismiss,
      "prompt": "",
      "title": title
    };
    if (operation === "shutdown") {
      modalProps.checkbox = "Force Quit (kills all child processes)";
    }

    this.confirmDialog(modalProps);
    return;
  }

  public execRemoteRelabelSession(id:string, data:string) {
    this.props.remote.relabelSession(id, data,
      () => {
        this.props.onTransition([id]);
      }, (error: string) => {
        alert("Could not label the session. \n" + error);
      });
  }

  public execRemoteSessionOp(operation:string, verb:string, ids: string[]) {
    this.props.remote.performSessionOp(operation, ids,
      () => {
        // tracking suspending sessions for status debouncing
        if (operation === "suspend") {
          const mills = new Date().getTime() + suspendDebounceMills;
          const sus = { ...this.state.suspending };
          for (const id of ids) {
            sus[id] = mills;
          }
          this.setState({"suspending": sus});

          // clear all suspending session tracking after time has elapsed
          const that = this;
          setTimeout(() => {
            const stateSus = { ...that.state.suspending };
            for (const id of ids) {
              stateSus[id] = null;
            }
            that.setState({"suspending": stateSus});
          }, suspendDebounceMills);
        }

        this.props.onTransition(ids);
        return;
      },
      (error: string) => {
        alert("Could not " + verb + " the session(s). \n" + error);
      }
    );
  }

  public relabelDialog(props: IModalProps) {
    const dismiss = (accepted: boolean, checked: boolean, prompt:string) => {
      const ele = document.getElementById("dialogHost");
      if (ele !== null) {
        ReactDOM.unmountComponentAtNode(ele);
      }
      props.onDismiss(accepted, checked, prompt);
    };
    ReactDOM.render(<Modal {...props} onDismiss={ dismiss } />, 
      document.getElementById("dialogHost"));
    return;
  }

  public confirmDialog(props: IModalProps) {
    const dismiss = (accepted: boolean, checked: boolean, input:string) => {
      const ele = document.getElementById("dialogHost");
      if (ele !== null) {
        ReactDOM.unmountComponentAtNode(ele);
      }
      props.onDismiss(accepted, checked, input);
    };
    ReactDOM.render(<Modal {...props} onDismiss={ dismiss } />, 
      document.getElementById("dialogHost"));
    return;
  }

  public componentDidMount() {
    // After attaching to the DOM, ensure we attach the CSRF token cookie.
    if (this.csrf.current !== null) {
      this.csrf.current.value = this.props.remote.getCsrfToken();
    }
  }

  private getIsRSession(session: ISession) : boolean {
    return !session.workbench || session.workbench === "RStudio";
  }

  private navigateSession(session: ISessionFormatted): void {
    // workaround - VS Code (code-server) cannot handle two session requests sent back-to-back, where
    // one of them is cancelled - this causes a 500 error to be returned in the majority of cases
    // for the second (non-cancelled) request - we check here to see if the session is already linked to
    // this is determined by reusing logic from Session.tsx, where we constantly update the session link 
    // if applicable
    //
    // if we know the session has a link, we do not attempt to also navigate here, as the browser will
    // already be navigating the user to the session (as a result of clicking the session card)
    // this lets us avoid the aforementioned race condition
    if (session.workbench === "VS Code") {
      const status = Session.sessionStatus(this.props.display.model.launcher_sessions, session, false);
      if (status === "idle") {
         return;
      }
    }

    if (this.props.display.model.launcher_sessions) {
      // Check to see if 
      this.props.remote.isSessionJobActive(session, (result: boolean) => {
        if (result) {
          // There's a job running for this session, so we can navigate there directly.
          if (!!session.workbench && session.workbench === "RStudio") {
            // R sessions need to inform the IDE that they were launched with the launcher
            window.location.href = session.url + "?launcher=1";
          } else {
            window.location.href = session.url;
          }
        } else {
          // No job running; we will need to start a new job to resume the session. Prompt for
          // the launch parameters for the new job.
          if (this.launchModal.current === null) {
            return;
          }
          this.launchModal.current.resumeSession(session);
        }
      },
        (error: string) => {
          alert(error);
        });
    } else {
      window.location.href = session.url;
    }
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
    let workingDir = "~";
    if (project !== null) {
      projectId = project.id;
      workingDir = project.path;
    }

    if (model.launcher_sessions) {
      // We're using the launcher, so open the dialog
      if (this.launchModal.current === null) {
        return;
      }
      this.launchModal.current.launchProjectSession(project, 
        this.props.display.newSessionName(projectId, model.workbenches),
        model.workbenches);
    } else {
      // We aren't using the launcher for sessions, so allocate a new session URL and navigate
      // there directly
      this.props.remote.newSessionUrl({
        launch_parameters: null,
        project_id: projectId,
        workbench: "RStudio", // external workbench sessions require the launcher
        working_directory: workingDir
      }, 
        (newSession: INewSession) => {
          window.location.href = newSession.url;
        });
    }
  }
}

