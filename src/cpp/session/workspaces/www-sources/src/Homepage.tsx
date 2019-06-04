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
import DisplayModel from "./DisplayModel"
import Job from './Job';
import LaunchModal from './LaunchModal';
import Modal from './Modal';
import { IModalProps } from './Modal';
import Model from './Model';
//import Project from './Project';
//import Published from './Published';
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
//      const projects = model.projects.map((p: IRecentProject):JSX.Element => {
//         const onNavigate = () => {
//            that.navigateProject(p);
//         }
//         return (
//            <Project project={p} key={p.id} onNavigate={onNavigate} /> )
//      });
      const activeJobs = model.active_jobs.map((j: IJob):JSX.Element => {
          return (
             <Job job={j} key={j.id} />);
      });
      const completedJobs = model.completed_jobs.map((j: IJob):JSX.Element => {
          return (
             <Job job={j} key={j.id} />);
      });
      // in launcher mode, only enable click-to-open for published content if we have a live session
//      const enableOpen = (model.has_sessions || !model.launcher_sessions);
//      const publishedApps = model.published_apps.map((p: IPublishRecord):JSX.Element => {
//          return (
//             <Published kind="app" enable={enableOpen} record={p} key={p.appPath}/>
//          );
//      });
//      const publishedReports = model.published_reports.map((p: IPublishRecord):JSX.Element => {
//          return (
//             <Published kind="report" enable={enableOpen} record={p} key={p.appPath}/>
//          );
//      });
//      const reload = () => {
//         window.location.reload();
//      }

       const rStudioHeader = (
        <div id="rStudioHeader">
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
                          <input className="menuItem" type="submit" value="Logout" />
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

//      let modelJobsErrors = model.jobs_error == null ? null : (
//          <div className="job-error alert alert-warning">
//             <span className="glyphicon glyphicon-warning-sign" />
//             &nbsp;&nbsp;
//             <strong>Job information unavailable.</strong> Sessions are read-only. Contact your administrator for help.
//             <div className="error-actions">
//                <button onClick={ reload }>Retry</button>
//                &nbsp;
//                <button data-toggle="collapse" data-target="#job-error-details">
//                   Error Details
//                </button>
//             </div>
//             <div className="collapse error-details" id="job-error-details">
//             <strong>{model.jobs_error.error.message}</strong> ({model.jobs_error.error.code})
//             {model.jobs_error.error.error && 
//                <div>
//                   <p>{model.jobs_error.error.error.message}</p>
//                   { model.jobs_error.error.error.location &&  
//                      <code>{model.jobs_error.error.error.location}</code> }
//                </div>
//             }
//             </div>
//          </div>
//      );

//      let projects = (
//                 <h3>Projects</h3>
//                 <table>
//                   <tr>
//                     <th colSpan={ 2 }>Recent Projects</th>
//                     <th>Directory</th>
//                     <th>Last Used</th>
//                     <th>Owner</th>
//                    </tr>
//                    {projects}
//                 </table>
//                 {!model.has_projects &&
//                   <div>
//                     <div className="empty-projects">No projects found.</div>
//                     <div className="empty-projects-help">
//                       {model.launcher_sessions &&
//                         <span>
//                           Learn more about <a href="https://www.rstudio.org/links/using_projects">using projects in RStudio.</a>
//                         </span>}
//                       {!model.launcher_sessions &&
//                         <span>
//                            <a href={model.new_project_url}>Create a new project</a>, 
//                             or learn more about <a href="https://www.rstudio.org/links/using_projects">using projects in RStudio.</a>
//                         </span>}
//                     </div> 
//                   </div>}
//               </div>
//      );

      const sessionsTitleButtons = !!model.has_sessions && enabled ? (
        <div className="actionBar inlnie showTitles">
          <button className="action newSession emphasize" type="button">
            <span className="actionTitle">New Session</span>
          </button>
          <button className="action suspend" type="button" onClick={this.suspendSessions}>
            <span className="actionTitle">Suspend all</span>
          </button>
          <button className="action suspend" type="button" onClick={this.shutdownSessions}>
            <span className="actionTitle">Quit all</span>
          </button>
        </div>
      ) : null;

      const sessionsTitle = (
        <div className="sectionTitle flex">
          <div>Sessions</div>
          {sessionsTitleButtons}
       </div>
      );

      const jobsTitle = (
        <div className="sectionTitle flex">
          <div>Jobs</div>
        </div>
      );

      const jobsElem = (
        <div>
          {activeJobs}
          {completedJobs}
        </div>
      );

//      let projectsTitle = (
//        <div className="sectionTitle flex">
//          <div>Projects</div>
//        </div>
//      );

//      let newProjectsElem = model.launcher_sessions ? null : (
//        <div className="button-bar">
//          <a href={model.open_project_url}>
//            <img src="images/openProject.png" className="open-project-icon"/>
//            <span>Open Project</span>
//          </a>
//          <span className="button-separator" />
//          <a href={model.new_project_url}>
//            <img src="images/newProject.png" />
//            <span>New Project</span>
//          </a>
//        </div>
//      );
//
//      let recentlyPublished = !model.has_published ? null : (
//        <div className="content-box">
//          <img className="header-image" src="images/recently-published.png" />
//          <h3>Recently Published</h3>
//          <table className="recently-published">
//          { model.has_apps && 
//            <tr>
//              <th colSpan={2}>App</th>
//              <th>Directory</th>
//              <th colSpan={2}>Published</th>
//            </tr> }
//          { publishedApps }
//          { model.has_reports && 
//            <tr>
//              <th colSpan={2}>Report</th>
//              <th>File</th>
//              <th colSpan={2}>Published</th>
//            </tr> }
//          { publishedReports }
//          </table>
//        </div>
//      );

    return (
      <div id="main">

        {rStudioHeader}

        {/* Container styling */} 
        <div className="band pushFooter">
        <div className="bandContent mainPage dontPadExtra">
        <div className="splitColumns withMobileMargins">

          {/* Left column */}
          <div className="column50">

            {/* Sessions  */}
            <div className="section extraMarginBottom">
              {sessionsTitle}
              {sessions}
            </div>
            {/* Jobs  */}
            <div className="section extraMarginBottom">
              {jobsTitle}
              {jobsElem}
            </div>
          </div>


          {/* Right column */}
          <div className="column40">
            {/* Projects  */}
            <div className="section extraMarginBottom">
            </div>
            {/* Recently published  */}
            <div className="section extraMarginBottom">
            </div>
          </div>

          <div id="dialogHost" />
          <LaunchModal remote={this.props.remote} display={this.props.display} ref={this.launchModal} />

        </div>
        </div>
        </div>

        <div id="rStudioFooter" className="band">
          <div className="bandContent verticalPadding">
            <div id="versionInfo">
              RStudio Server Pro {model.version}, build {model.build} ({model.short_commit})
            </div>
            <div id="logos">
              <div id="copyright">
                &copy; 2009 &ndash; 2019 &nbsp;
                <a href="https://www.rstudio.com" target="_blank" rel="noopener noreferrer">RStudio, Inc.</a>
              </div>
            </div>
          </div>
        </div>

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

//   private navigateProject(project: IRecentProject): void {
//      this.launchProjectSession(project);
//   }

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

