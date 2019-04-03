/*
 * Homepage.tsx
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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
import About from './About';
import DisplayModel from "./DisplayModel"
import Job from './Job';
import LaunchModal from './LaunchModal';
import Modal from './Modal';
import { IModalProps } from './Modal';
import Model from './Model';
import Project from './Project';
import Published from './Published';
import Session from './Session';

interface IHomepageState {
   select_all: boolean;
}

interface IHomepageProps {
   display: DisplayModel;
   remote: Model;
   transitioning: string[];
   onTransition: (sessionIds: string[]) => void;
}

enum SelectionType {
   AllSessions,
   RunningSessions
}

const OpenFilesWarning = 
   "All of the open files in the sessions will be closed without saving, " +
   "and any R global environment data will be lost.";

/**
 * The Homepage class is the top-level component housing state from the server, and maintains lists
 * of each collection (sessions, projects, etc).
 */
export default class Homepage extends React.Component <IHomepageProps, IHomepageState> {
   private sessions: Array <React.RefObject<Session>>;
   private selectAll: React.RefObject<HTMLInputElement>;
   private launchModal: React.RefObject<LaunchModal>;
   private csrf: React.RefObject<HTMLInputElement>;

   constructor(props: IHomepageProps) {
      super(props);

      this.state = {
         select_all: false
      }

      this.sessions = [];

      this.applySelectAll     = this.applySelectAll.bind(this);
      this.killSessions       = this.killSessions.bind(this);
      this.launchEmptySession = this.launchEmptySession.bind(this);
      this.setSelectAll       = this.setSelectAll.bind(this);
      this.shutdownSessions   = this.shutdownSessions.bind(this);
      this.suspendSessions    = this.suspendSessions.bind(this);
      this.toggleSelectAll    = this.toggleSelectAll.bind(this);

      this.csrf        = React.createRef<HTMLInputElement>();
      this.launchModal = React.createRef<LaunchModal>();
      this.selectAll   = React.createRef<HTMLInputElement>();
   }

   public render() {
      const that = this;
      const model = this.props.display.model;
      const enabled = model.jobs_error === null;
      this.sessions = [];
      const sessions = model.sessions.map((s: ISessionFormatted):JSX.Element => {
         const ref = React.createRef<Session>();
         const transitioning = this.props.transitioning.findIndex((c) => c === s.id) >= 0;
         const onSelection = (selected: boolean) => {
            that.syncSelectAll();
            return;
         };
         const onQuit = () => {
            that.quitSession(s);
         };
         const onNavigate = () => {
            that.navigateSession(s);
         };
         const onForceQuit = () => {
          if (s.workbench === "RStudio") {
            that.performSessionOperation("kill", "force quit", "Force Quit Session", OpenFilesWarning +
              "\n\nAdditionally, all child processes of the session will be killed.", [s.id]);
          }
          else {
            that.performSessionOperation("kill", "force quit", "Force Quit Session", "", [s.id]);
          }
         };
         const onSuspend = () => {
            that.props.remote.performSessionOp("suspend", [s.id],
               () => {
                  this.props.onTransition([s.id]);
                  return;
               },
               (error: string) => {
                  alert("Could not suspend the session. \n" + error);
               });
         };
         this.sessions.push(ref);
         return (
            <Session session={s} key={s.id} ref={ref} transitioning={transitioning}
                     remote={this.props.remote}
                     launcher={model.launcher_sessions}
                     onSelection={onSelection} onQuit={onQuit} onNavigate={onNavigate}
                     onForceQuit={onForceQuit} onSuspend={onSuspend}/> )
      });
      const projects = model.projects.map((p: IRecentProject):JSX.Element => {
         const onNavigate = () => {
            that.navigateProject(p);
         }
         return (
            <Project project={p} key={p.id} onNavigate={onNavigate} /> )
      });
      const activeJobs = model.active_jobs.map((j: IJob):JSX.Element => {
          return (
             <Job job={j} key={j.id} />);
      });
      const completedJobs = model.completed_jobs.map((j: IJob):JSX.Element => {
          return (
             <Job job={j} key={j.id} />);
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
      return (
         <div id="view" className={"container " + (enabled ? "enabled" : "disabled")}>
            <form method="post" action="../../../auth-sign-out">
              <input type="hidden" name="csrf-token" ref={this.csrf}/>
              <div className="header-box">
                <img className="logo-image" src="images/rstudio-logo.png" />
                <span className="username">
                 { model.username }
                 <input type="image" alt="Sign Out" src="images/signOut.png" />
                </span>
                <h2>RStudio Server Pro</h2>
              </div>
            </form>
            { model.jobs_error !== null && 
               <div className="job-error alert alert-warning">
                  <span className="glyphicon glyphicon-warning-sign" />
                  &nbsp;&nbsp;
                  <strong>Job information unavailable.</strong> Sessions are read-only. Contact your administrator for help.
                  <div className="error-actions">
                     <button onClick={ reload }>Retry</button>
                     &nbsp;
                     <button data-toggle="collapse" data-target="#job-error-details">
                        Error Details
                     </button>
                  </div>
                  <div className="collapse error-details" id="job-error-details">
                  <strong>{model.jobs_error.error.message}</strong> ({model.jobs_error.error.code})
                  {model.jobs_error.error.error && 
                     <div>
                        <p>{model.jobs_error.error.error.message}</p>
                        { model.jobs_error.error.error.location &&  
                           <code>{model.jobs_error.error.error.location}</code> }
                     </div>
                  }
                  </div>
               </div>
            }
            <div className="row">
               <div className="col-md-9 col-xs-9">
                  <h3 className="task-header">Active Sessions</h3>
                  { model.has_sessions && enabled && [
                     ( <button className="new-session" onClick={this.launchEmptySession}><img src="images/newSession.png" className="task-tools-img" /> New</button> ), 
                     ( <button className="task-tools" name="task-tools" onClick={this.suspendSessions}><span className="glyphicon glyphicon-download-alt" /> Suspend </button> ), 
                     ( <button className="task-tools" name="task-tools" onClick={this.shutdownSessions}><img src="images/shutdownSession.png" className="task-tools-img" /> Quit</button> ), 
                     ( <button className="task-tools" name="task-tools" onClick={this.killSessions}><img src="images/killSession.png" className="task-tools-img" /> Force Quit </button> ), 
                  ] }
               </div>
               <div className="col-md-3 col-xs-3 text-right">
                  { model.has_sessions && enabled &&
                    <button className="task-tools select-all" name="task-tools" onClick={this.toggleSelectAll}> Select All <input type="checkbox" id="select-all" ref={this.selectAll} onClick={this.setSelectAll} /></button>
                  }
               </div>
            </div>
            <div className="row task-list">
              {sessions.length === 0 && enabled &&
                 <div className="col-md-4 col-xs-6">
                   <div className="task">
                     <img src="images/rstudio.png" className="task-icon" />
                     <a className="task-header" href="#" onClick={this.launchEmptySession}>New Session</a>
                     <a className="task-info" href="#" onClick={this.launchEmptySession}>
                       Create a new R session<br />
                       <br />
                       <br />
                     </a>
                  </div>
                 </div>}
               {sessions}
            </div>
            { model.has_active_jobs && [
               (<div className="row">
                  <div className="col-md-9 col-xs-9">
                     <h3 className="task-header">Active Jobs</h3>
                  </div>
                </div>),
                (<div className="row task-list">
                  {activeJobs}
               </div>)
            ] }
            { model.has_completed_jobs && [(
               <div className="row">
                  <div className="col-md-9 col-xs-9">
                     <h3 className="task-header">Completed Jobs ({completedJobs.length})</h3>
                     <button className="task-tools expander" name="task-tools" data-toggle="collapse" data-target="#completed-row" aria-expanded="false" aria-controls="completed-row"> Show </button>
                  </div>
               </div>),
               (<div className="row task-list collapse" id="completed-row">
                  {completedJobs}
                </div>)
            ] }
            <div className="row content-list">
            <div className="col-md-8 col-xs-8">
              <div className="content-box">
               <img className="header-image" src="images/rstudio-project-large.png" />
                {!model.launcher_sessions && (
                   <div className="button-bar">
                     <a href={model.open_project_url}>
                       <img src="images/openProject.png" className="open-project-icon"/>
                       <span>Open Project</span>
                     </a>
                     <span className="button-separator" />
                     <a href={model.new_project_url}>
                       <img src="images/newProject.png" />
                       <span>New Project</span>
                     </a>
                   </div>)}
                <h3>Projects</h3>
                <table>
                  <tr>
                    <th colSpan={ 2 }>Recent Projects</th>
                    <th>Directory</th>
                    <th>Last Used</th>
                    <th>Owner</th>
                   </tr>
                   {projects}
                </table>
                {!model.has_projects &&
                  <div>
                    <div className="empty-projects">No projects found.</div>
                    <div className="empty-projects-help">
                      {model.launcher_sessions &&
                        <span>
                          Learn more about <a href="https://www.rstudio.org/links/using_projects">using projects in RStudio.</a>
                        </span>}
                      {!model.launcher_sessions &&
                        <span>
                           <a href={model.new_project_url}>Create a new project</a>, 
                            or learn more about <a href="https://www.rstudio.org/links/using_projects">using projects in RStudio.</a>
                        </span>}
                    </div> 
                  </div>}
              </div>
              { model.has_published && <div className="content-box">
                   <img className="header-image" src="images/recently-published.png" />
                   <h3>Recently Published</h3>
                   <table className="recently-published">
                   { model.has_apps && 
                     <tr>
                       <th colSpan={2}>App</th>
                       <th>Directory</th>
                       <th colSpan={2}>Published</th>
                     </tr> }
                   { publishedApps }
                   { model.has_reports && 
                     <tr>
                       <th colSpan={2}>Report</th>
                       <th>File</th>
                       <th colSpan={2}>Published</th>
                     </tr> }
                   { publishedReports }
                   </table>
                </div> }
            </div>
            <div className="col-md-4 col-xs-4">
               <About />
            </div>
            </div>
            <div className="row">
              <div className="col-md-12 text-muted">
               RStudio Server Pro {model.version}, build {model.build} ({model.short_commit}). &copy; 2009 &ndash; 2019 RStudio, Inc. 
              </div>
            </div>
            <div id="dialogHost" />
            <LaunchModal remote={this.props.remote} display={this.props.display} ref={this.launchModal} />
        </div>
      );
   }

   /**
    * Callback for the Select All checkbox
    */
   public setSelectAll(event: React.MouseEvent) {
      // prevent the event from propagating to the parent button (which would cause the button to
      // invert the state of the checkbox again)
      event.stopPropagation();

      // apply the new state of the checkbox
      this.applySelectAll();
   }

   /**
    * Applies the current state of the Select All checkbox to the sessions.
    */
   public applySelectAll() {
      if (this.selectAll.current === null) {
         return;
      }
      const selectAll = this.selectAll.current.checked;
      for (const session of this.sessions) {
         if (session.current !== null) {
            session.current.setSelected(selectAll);
         }
      }
   }

   /**
    * Toggles, and applies, the state of the Select All checkbox
    */
   public toggleSelectAll() {
      if (this.selectAll.current === null) {
         return;
      }

      this.selectAll.current.checked = !this.selectAll.current.checked;
      this.applySelectAll();
      return;
   }
   
   /**
    * Starts an "empty" session--that is, one not associated with a specific project
    */
   public launchEmptySession() {
      this.launchProjectSession(null);
   }

   public suspendSessions() {
      this.performSessionOperation("suspend", "suspend", "Suspend Sessions", "",
         this.selectedIDs(SelectionType.RunningSessions));
      return;
   }

   public shutdownSessions() {
      this.performSessionOperation("shutdown", "quit", "Quit Sessions", OpenFilesWarning,
         this.selectedIDs(SelectionType.AllSessions));
      return;
   }

   public killSessions() {
      this.performSessionOperation("kill", "force quit", "Force Quit Sessions", OpenFilesWarning +
         "\n\nAdditionally, all child processes of the sessions will be killed.", 
         this.selectedIDs(SelectionType.AllSessions));
      return;
   }

   public performSessionOperation(operation: string, verb: string, title: string, 
                                  confirmation: string, ids: string[]) {

      // ensure the user made a selection
      if (ids.length === 0) {
         if (operation !== "shutdown") {
            alert("No running sessions selected. Please select at least running session to " +
               verb);
         } else {
            alert("Please select at least one session to " + verb);
         }
         return;
      }

      // disallow suspend and quit for Jupyter sessions
      for (const session of this.sessions) {
        if (session.current &&
            session.current.isSelected() &&
            session.current.props.session.workbench !== "RStudio" &&
            (operation === "shutdown" || operation === "suspend")) {
           alert("Jupyter sessions may only be force quit");
           return;   
        }
      }

      // callback when dialog is dismissed
      const dismiss = (accepted: boolean) => {
         // ignore if canceled
         if (!accepted) {
            return;
         }
         
         // clear the selection state of the sessions we're working with
         for (const session of this.sessions) {
            if (session.current === null) {
               continue;
            }

            if (ids.findIndex((s: string) => session.current!.props.session.id === s) >= 0) {
               if (session.current !== null) {
                  session.current.setSelected(false);
               }
            }
         }

         // ask the model to perform the requested operation
         this.props.remote.performSessionOp(operation, ids,
            () => {
               this.props.onTransition(ids);
               return;
            },
            (error: string) => {
               alert("Could not " + verb + " the selected sessions. \n" + error);
            });
      };

      // create and show confirmation dialog
      this.confirmDialog({
         "acceptText":  title,
         "cancellable": true,
         "contents":    "Are you sure you want to " + verb + 
                        ((ids.length === 1) ? " the selected session" :
                                              " all of the selected sessions") + "? " +
                        confirmation,
         "onDismiss":   dismiss,
         "title":       title
      });
      return;
   }

   public confirmDialog(props: IModalProps) {
      const dismiss = (accepted: boolean) => {
         const ele = document.getElementById("dialogHost");
         if (ele !== null) {
            ReactDOM.unmountComponentAtNode(ele);
         }
         props.onDismiss(accepted);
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

   private quitSession(session: ISession): void {
      if (this.props.display.model.launcher_sessions) {
         this.props.remote.isSessionJobActive(session, (result: boolean) => {
            if (result) {
               // There's a job running for this session, so we can ask the user for a grateful
               // session quit.
               window.location.href = session.url + "?action=quit_to_home&launcher=1";
            } else {
               // No job running, so don't bother to set one up; just quit directly
               this.performSessionOperation("shutdown", "quit", "Quit " + session.display_name,
                  OpenFilesWarning, [ session.id ]);
            }
         },
         (error: string) => {
            alert(error);
         });
      } else {
         // not using launcher jobs, quit directly
         window.location.href = session.url + "?action=quit_to_home";
      }
   }

   private navigateSession(session: ISession): void {
      if (this.props.display.model.launcher_sessions) {
         // Check to see if 
         this.props.remote.isSessionJobActive(session, (result: boolean) => {
            if (result) {
               // There's a job running for this session, so we can navigate there directly.
               if (session.workbench === "RStudio") {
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

   private syncSelectAll() {
      if (this.selectAll.current === null) {
         return;
      }
      let all = true;
      for (const session of this.sessions) {
         if (session.current &&
             !session.current.isSelected()) {
            all = false;
            break;
         }
      }
      this.selectAll.current.checked = all;
   }

   /**
    * Returns the IDs of all selected sessions.
    */
   private selectedIDs(kind: SelectionType): string[] {
      const ids = new Array<string>();
      for (const session of this.sessions) {
         if (session.current &&
             session.current.isSelected()) {
            if (kind === SelectionType.RunningSessions && 
                !session.current.props.session.running) {
               // if we were asked for running sessions only, ignore this one
               continue;
            }
            ids.push(session.current.props.session.id);
         }
      }
      return ids;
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
            workbench: "RStudio", // Jupyter sessions require the launcher
            working_directory: workingDir
         }, 
         (newSession: INewSession) => {
            window.location.href = newSession.url;
         });
      }
   }
}

