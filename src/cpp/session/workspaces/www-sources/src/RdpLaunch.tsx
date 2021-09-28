/*
 * RdpLaunch.tsx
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

import { IRecentProject, ISession } from "./client/Interface";
import * as React from "react";
import CSSLoader from "./CSSLoader";
import DisplayModel from "./client/DisplayModel";
import LaunchModal from "./LaunchModal";
import Model from "./client/Model";
import { Alerts, warn as alertWarn } from "./Alerts";

interface IRdpLaunchProps {
   display: DisplayModel;
   remote: Model;
   transitioning: string[];
   onTransition: (sessionIds: string[]) => void;
}

function onError(error: string) {
   alertWarn("Warning", error);
}

export default class RdpLaunch extends React.Component<IRdpLaunchProps> {
   private launchModal: React.RefObject<LaunchModal>;
   private csrf: React.RefObject<HTMLInputElement>;
   private sessionId: string | null;

   constructor(props: IRdpLaunchProps) {
      super(props);

      this.csrf = React.createRef<HTMLInputElement>();
      this.launchModal = React.createRef<LaunchModal>();

      const params = new URLSearchParams(window.location.search);
      this.sessionId = params.get("sessionId");
   }

   public render() {
      return (
         <div id="main">
            <CSSLoader />
            <LaunchModal
               remote={this.props.remote}
               display={this.props.display}
               hideCancel={true}
               forceNav={true}
               onError={onError}
               ref={this.launchModal}
            />
            <Alerts />
         </div>
      );
   }

   public onCancel() {
      window.close();
   }

   public componentDidMount() {
      if (this.launchModal.current) {
         if (this.sessionId) {
            const session = this.props.display.model.sessions.find((s) => s.id === this.sessionId);
            if (session) {
               this.resumeSession(session);
            } else {
               this.launchEmptySession();
            }
         } else {
            this.launchEmptySession();
         }
      }

      if (this.csrf.current !== null) {
         this.csrf.current.value = this.props.remote.getCsrfToken();
      }
   }

   public launchEmptySession() {
      this.launchProjectSession(null);
   }

   public resumeSession(session: ISession) {
      if (this.launchModal.current) {
         this.launchModal.current.resumeSession(session);
      }
   }

   private launchProjectSession(project: IRecentProject | null) {
      const model = this.props.display.model;

      const projectId = model.empty_project_id;

      if (this.launchModal.current) {
         this.launchModal.current.launchProjectSession(
            project,
            this.props.display.newSessionName(projectId, model.workbenches),
            model.workbenches
         );
      }
   }
}
