/*
 * App.tsx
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
import './App.css';
import Job from './Job';
import LaunchModal from './LaunchModal';
import Modal from './Modal';
import { IModalProps } from './Modal';
import Model from './Model';
import Project from './Project';
import Session from './Session';

interface IHomepageState {
   select_all: boolean;
   model: IModel;
}

interface IHomepageProps {
   model: IModel;
   remote: Model;
}

export default class Homepage extends React.Component <IHomepageProps, IHomepageState> {
   private sessions: Array <React.RefObject<Session>>;
   private selectAll: React.RefObject<HTMLInputElement>;
   private launchModal: React.RefObject<LaunchModal>;

   constructor(props: any) {
      super(props);

      this.state = {
         model: props.model,
         select_all: false
      }

      this.killSessions = this.killSessions.bind(this);
      this.sessions = [];
      this.selectAll = React.createRef<HTMLInputElement>();
      this.toggleSelectAll = this.toggleSelectAll.bind(this);
      this.applySelectAll = this.applySelectAll.bind(this);
      this.launchModal = React.createRef<LaunchModal>();
      this.launchEmptySession = this.launchEmptySession.bind(this);
   }

   public render() {
      const that = this;
      const model = this.state.model;
      this.sessions = [];
      const sessions = model.sessions.map((s: ISession):JSX.Element => {
         const ref = React.createRef<Session>();
         const onSelection = (selected: boolean) => {
            that.syncSelectAll();
            return;
         };
         this.sessions.push(ref);
         return (
            <Session session={s} key={s.id} ref={ref} onSelection={onSelection} /> )
      });
      const projects = model.projects.map((p: IRecentProject):JSX.Element => {
          return (
            <Project project={p} key={p.id} /> )
      });
      const activeJobs = model.active_jobs.map((j: IJob):JSX.Element => {
          return (
             <Job job={j} key={j.id} />);
      });
      const completedJobs = model.completed_jobs.map((j: IJob):JSX.Element => {
          return (
             <Job job={j} key={j.id} />);
      });
      return (
         <div id="view" className="container">
            <form method="post" action="../../../auth-sign-out">
              <input type="hidden" name="csrf-token" id="csrf-token"/>
              <div className="header-box">
                <img className="logo-image" src="images/rstudio-logo.png" />
                <span className="username">
                 { model.username }
                 <input type="image" alt="Sign Out" src="images/signOut.png" />
                </span>
                <h2>RStudio Server Pro</h2>
              </div>
            </form>
            <div className="row">
               <div className="col-md-9 col-xs-9">
                  <h3 className="task-header">Active Sessions</h3>
                  <button className="new-session" onClick={this.launchEmptySession}><img src="images/newSession.png" className="task-tools-img" /> New</button>
                  <button className="task-tools" name="task-tools" onClick={this.suspendSessions}><span className="glyphicon glyphicon-download-alt" /> Suspend </button>
                  <button className="task-tools" name="task-tools" onClick={this.shutdownSessions}><img src="images/shutdownSession.png" className="task-tools-img" /> Quit</button>
                  <button className="task-tools" name="task-tools" onClick={this.killSessions}><img src="images/killSession.png" className="task-tools-img" /> Force Quit </button>
               </div>
               <div className="col-md-3 col-xs-3 text-right">
                  { /* TODO display only if there are sessions */ }
                  <button className="task-tools select-all" name="task-tools" onClick={this.toggleSelectAll}> Select All <input type="checkbox" id="select-all" ref={this.selectAll} onClick={this.applySelectAll} /></button>
               </div>
            </div>
            <div className="row task-list">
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
                     <button className="task-tools" name="task-tools" data-toggle="collapse" data-target="#completed-row" aria-expanded="false" aria-controls="completed-row"> Show </button>
                  </div>
               </div>),
               (<div className="row task-list collapse" id="completed-row">
                  {completedJobs}
                </div>)
            ] }
            <div className="row">
            <div className="col-md-8 col-xs-8">
              <div className="content-box">
               <img className="header-image" src="images/rstudio-project-large.png" />
                {model.spawner_sessions && (
                   <div className="button-bar">
                     <a href="{{open_project_url}}">
                       <img src="images/openProject.png" className="open-project-icon"/>
                       <span>Open Project</span>
                     </a>
                     <span className="button-separator" />
                     <a href="{{new_project_url}}">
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
                { !model.has_projects && <div>
                  <div className="empty-projects">No projects found.</div>
                  <div className="empty-projects-help"><a href="{{new_project_url}}">Create a new project</a>, or learn more about <a href="https://www.rstudio.org/links/using_projects">using projects in RStudio.</a></div>
                  </div> }
              </div>

            <div className="col-md-4 col-xs-4">
              <div className="content-box">
                <img className="header-image" src="images/help-large.png" />
                <h3>About</h3>
                <div className="row help-content">
                  <div className="col-lg-6 col-md-12 col-xs-12">
                    <h4 className="help-header">
                      <img src="images/r-2x.png" /> R Resources
                    </h4>
                    <ul className="list-unstyled">
                      <li><a href="https://www.rstudio.org/links/r-online-learning" target="_blank">Learning R Online</a></li>
                      <li><a href="https://cran.rstudio.com/web/views/" target="_blank">CRAN Task Views</a></li>
                      <li><a href="https://stackoverflow.com/questions/tagged/r" target="_blank">R on StackOverflow</a></li>
                      <li><a href="https://www.rstudio.org/links/help-with-r" target="_blank">Getting Help with R</a></li>
                    </ul>
                  </div>
                  <div className="col-lg-6 col-md-12 col-xs-12">
                    <h4 className="help-header">
                      <img src="images/rstudio-2x.png" /> RStudio
                    </h4>
                    <ul className="list-unstyled">
                      <li><a href="https://www.rstudio.org/links/rstudio-support" target="_blank">RStudio IDE Support</a></li>
                      <li><a href="https://www.rstudio.org/links/cheat_sheets" target="_blank">RStudio Cheat Sheets</a></li>
                      <li><a href="https://twitter.com/rstudiotips" target="_blank">RStudio Tip of the Day</a></li>
                      <li><a href="https://www.rstudio.org/links/rstudio-r-packages" target="_blank">RStudio Packages</a></li>
                      <li><a href="https://www.rstudio.org/links/rstudio-products" target="_blank">RStudio Products</a></li>
                    </ul>
                  </div>
               </div>
              </div>
            </div>
            </div>
            </div>
            <div className="row">
              <div className="col-md-12 text-muted">
               RStudio Server Pro {model.version}, build {model.build} ({model.short_commit}). &copy; 2009 &ndash; 2018 RStudio, Inc. 
              </div>
            </div>
            <div id="dialogHost" />
            <LaunchModal remote={this.props.remote} ref={this.launchModal} />
        </div>
      );
   }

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

   public toggleSelectAll() {
      if (this.selectAll.current === null) {
         return;
      }

      this.selectAll.current.checked = !this.selectAll.current.checked;
      this.applySelectAll();
      return;
   }
   
   public launchEmptySession() {
      if (this.launchModal.current === null) {
         return;
      }
      this.launchModal.current.launchProjectSession(null, "R Session");
      return;
   }

   public suspendSessions() {
      return;
   }

   public shutdownSessions() {
      return;
   }

   public killSessions() {
      const ids = this.selectedIDs();
      const dismiss = (accepted: boolean) => {
         if (accepted) {
            this.props.remote.performSessionOp("kill", ids,
               () => {
                  // TODO: change opacity
                  return;
               },
               (error: string) => {
                  alert("Could not kill the selected sessions. \n" + error);
               });
         }
      };
      this.confirmDialog({
         acceptText: "Proceed anyway",
         cancellable: true,
         contents: "Do you really want to kill sessions " + ids.join(", ") + "?",
         onDismiss: dismiss,
         title: "Confirm session kill"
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

   private selectedIDs(): string[] {
      const ids = new Array<string>();
      for (const session of this.sessions) {
         if (session.current &&
             session.current.isSelected()) {
            ids.push(session.current.props.session.id);
         }
      }
      return ids;
   }
}

