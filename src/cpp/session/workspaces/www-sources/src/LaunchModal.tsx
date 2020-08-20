/*
 * LaunchModal.tsx
 *
 * Copyright (C) 2020 by RStudio, PBC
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

/* tslint:disable:no-reference */
/// <reference path="../../../../server/launcher/www-launcher/js/launcher.d.ts" />

import * as React from 'react';
import DisplayModel from "./DisplayModel"
import Model from './Model'
import SessionLauncher from './SessionLauncher'

export interface IModalProps {
   remote: Model;
   display: DisplayModel;
   hideCancel?: boolean;
   forceNav?: boolean;
}

interface IModalState {
   title: string;
   ok: string;
}

export default class LaunchModal extends React.Component <IModalProps, IModalState> {
   private modal: React.RefObject<HTMLDivElement>;
   private body: React.RefObject<HTMLParagraphElement>;
   private launcher: LauncherUI | null;
   private project: IRecentProject | null;
   private session: ISession | null;

   constructor(props: any) {
      if (props.hideCancel === undefined) {
         props.hideCancel = false;
      }

      if (props.forceNav === undefined) {
         props.forceNav = false;
      }

      super(props);
      this.state = {
         ok: "",
         title: "",
      };

      this.body = React.createRef<HTMLParagraphElement>();
      this.modal = React.createRef<HTMLDivElement>();
      this.launcher = null;
      this.session = null;
      this.project = null;

      this.accept = this.accept.bind(this);
      this.launchProjectSession = this.launchProjectSession.bind(this);
   }

   public render() {
      
      return (
         <div className="modal fade" ref={this.modal} tabIndex={ -1 } role="dialog" aria-labelledby="launcher-modal" data-backdrop="false">
           <div className="modal-dialog" role="document">
             <div className="rstudio-modal modal-content">
               <div className="modal-header">
                 <h4 className="modal-title">{this.state.title}</h4>
               </div>
               <div className="modal-body">
                 <p ref={this.body}/>
               </div>
               <div className="modal-footer"> 
                 {!this.props.hideCancel && 
                 <button id="launchDialogCancelBtn" type="button" className="btn btn-default" data-dismiss="modal">
                   Cancel
                 </button>
                 }
                 <button id="launchDialogOkBtn" type="button" className="btn btn-primary" onClick={this.accept}>
                   {this.state.ok}
                 </button>
               </div>
             </div>
           </div>
         </div>
      );
   }

   public accept() {
      // hide the modal if it's currently visible
      if (this.modal.current !== null) {
         $(this.modal.current).modal("hide");
      }

      // ignore if we weren't expecting a launch
      if (this.launcher == null) {
         return;
      }

      // read the parameters for the launch; don't try to launch if we don't have any (this signals
      // that the user has requested an invalid configuration)
      const params = this.launcher.getLaunchSpec();
      if (params === null) {
         return;
      }

      const workbench = this.launcher.getWorkbench();

      // infer project ID to launch
      let projectId = this.props.display.model.empty_project_id;
      if (this.project !== null) {
         projectId = this.project.id;
      } else if (this.session !== null) {
         projectId = this.session.working_dir;
      }

      // infer working directory
      let workingDir = "~";
      if (this.project !== null) {
         workingDir = this.project.path;
      } else if (this.session !== null) {
         workingDir = this.session.working_dir;
      }

      // infer path (needed for Jupyter notebook launches)
      let path = "";
      if (this.project && !this.project.id) {
         path = this.project.path;
      }
      
      // infer name (needed for Jupyter notebook launches)
      let name = "";
      if (this.project && !this.project.id) {
         name = this.project.name;
      }
      
      const sessionLauncher = new SessionLauncher(this.props.remote, workbench, params, 
         this.props.display.model.systemUsername, projectId, workingDir, path, name);

      if (this.session === null) {
         sessionLauncher.launch(this.props.forceNav);
      } else {
         sessionLauncher.relaunch(this.session, this.props.forceNav);
      }

      // clear state for next launch
      this.launcher = null;
      this.project = null;
      this.session = null;
   }

   public resumeSession(session: ISession): void {
      // By default, we resume the session...
      let verb = "Resume";
      if (session.running) {
         // ... but if the session thinks it's running, we're actually doing a restore.
         verb = "Restore";
      }
      this.setState({
         ok: verb + " Session",
         title: verb + " Session"
      });
      if (this.modal.current !== null &&
          this.body.current !== null) {
         this.session = session;
         this.launcher = launcherUi(this.body.current, "..", {
            "default_names": [this.session.display_name],
            "launch_spec": this.session.launch_parameters,
            "show_clusters": ShowClusterType.Interactive,
            "show_workbenches": false,
            "workbenches": ["RStudio"], // only R sessions may be resumed
         });
         $(this.modal.current).modal("show");
      }
   }

   public launchProjectSession(project: IRecentProject | null, 
                               defaultNames: string[],
                               workbenches: string[]) {
      this.setState({
         ok: (project === null ? "Start Session": "Start Project"),
         title: (project === null ? "New Session" : "New Project Session: " + project.name),
      })
      if (this.modal.current !== null &&
          this.body.current !== null) {
         this.project = project;
         const isJupyterProject = project && !project.id;

         // filter available workbenches based on project type
         // if this is an RStudio project, then we can only launch with RStudio
         // otherwise, if this is a Jupyter notebook, we can only launch with Jupyter Notebook
         let allowedWorkbenches = [];
         if (project === null) {
            allowedWorkbenches = workbenches;
         } else if (!isJupyterProject) {
            allowedWorkbenches = ["RStudio"];
         } else {
            allowedWorkbenches = workbenches.filter(value => value.startsWith("Jupyter"));
         }
                                                 
         this.launcher = launcherUi(this.body.current, "..", {
            "default_names": defaultNames,
            "launch_spec": null,
            "show_clusters": ShowClusterType.Interactive,
            "show_workbenches": true,
            "workbenches": allowedWorkbenches,
         });
         $(this.modal.current).modal("show");
      }
   }
}
