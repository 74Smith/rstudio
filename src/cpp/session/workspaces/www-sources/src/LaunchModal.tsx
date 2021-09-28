/*
 * LaunchModal.tsx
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

/* tslint:disable:no-reference */

import { IRecentProject, ISession } from "./client/Interface";
import * as React from "react";
import DisplayModel from "./client/DisplayModel";
import Model from "./client/Model";
import Modal, { IModalProps } from "./comps/Modal";
import SessionLauncher from "./client/SessionLauncher";

export interface ILaunchModalProps extends IModalProps {
   remote: Model;
   display: DisplayModel;
   hideCancel: boolean;
   forceNav: boolean;
   onError: (error: string) => void;
}

interface IModalState {
   title: string;
   ok: string;
   visible: boolean;
}

export default class LaunchModal extends React.Component<ILaunchModalProps, IModalState> {
   private body = React.createRef<HTMLParagraphElement>();
   private launcher: LauncherUI | null;
   private project: IRecentProject | null;
   private session: ISession | null;

   constructor(props: ILaunchModalProps) {
      super(props);
      this.state = {
         ok: "",
         title: "",
         visible: false,
      };

      this.launcher = null;
      this.session = null;
      this.project = null;

      this.onDismiss = this.onDismiss.bind(this);
      this.launchProjectSession = this.launchProjectSession.bind(this);
   }

   private onDismiss(accepted: boolean) {
      if (accepted) {
         this.accept();
      }

      // hide the modal if it's currently visible
      this.setModalVisible(false);
   }

   public render() {
      return (
         <Modal
            title={this.state.title}
            visible={this.state.visible}
            acceptText={this.state.ok}
            onDismiss={this.onDismiss}
            cancellable={true}
         >
            <p ref={this.body} />
         </Modal>
      );
   }

   private setModalVisible(show = true) {
      this.setState({ visible: show });
   }

   public async accept() {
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

      const sessionLauncher = new SessionLauncher(
         this.props.remote,
         workbench,
         params,
         this.props.display.model.systemUsername,
         projectId,
         workingDir,
         path,
         name
      );

      try {
         if (this.session === null) {
            await sessionLauncher.launch(this.props.forceNav);
         } else {
            await sessionLauncher.relaunch(this.session, this.props.forceNav);
         }
      } catch (err) {
         this.props.onError((err as Error).message);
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
         title: verb + " Session",
      });
      if (this.body.current !== null) {
         this.session = session;
         this.launcher = launcherUi(this.body.current, "..", {
            default_names: [this.session.display_name],
            launch_spec: this.session.launch_parameters,
            show_clusters: ShowClusterType.Interactive,
            show_workbenches: false,
            workbenches: ["RStudio"], // only R sessions may be resumed
         });
         this.setModalVisible();
      }
   }

   public launchProjectSession(
      project: IRecentProject | null,
      defaultNames: string[],
      workbenches: string[]
   ) {
      this.setState({
         ok: project === null ? "Start Session" : "Start Project",
         title: project === null ? "New Session" : "New Project Session: " + project.name,
      });
      if (this.body.current !== null) {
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
            allowedWorkbenches = workbenches.filter((value) => value.startsWith("Jupyter"));
         }

         this.launcher = launcherUi(this.body.current, "..", {
            default_names: defaultNames,
            launch_spec: null,
            show_clusters: ShowClusterType.Interactive,
            show_workbenches: true,
            workbenches: allowedWorkbenches,
         });
         this.setModalVisible();
      }
   }
}
