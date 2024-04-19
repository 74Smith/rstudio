/*
 * RdpLaunch.tsx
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

import { IRecentProject, ISession } from './client/Interface';
import React from 'react';
import CSSLoader from './CSSLoader';
import DisplayModel from './client/DisplayModel';
import HomepageClient from './client/HomepageClient';
import { Alerts } from './alerts/Alerts';
import { LauncherDialog } from 'launcher/LauncherDialog';

interface IRdpLaunchProps {
   display: DisplayModel;
   remote: HomepageClient;
}

export default class RdpLaunch extends React.Component<IRdpLaunchProps> {
   private csrf: React.RefObject<HTMLInputElement>;

   constructor(props: IRdpLaunchProps) {
     super(props);

     this.csrf = React.createRef<HTMLInputElement>();
   }

   public render() {
     return (
       <div id="main">
         <CSSLoader />
         <LauncherDialog remote={ this.props.remote }/>
         <Alerts />
       </div>
     );
   }

   public onCancel() {
     window.close();
   }

   public componentDidMount() {
     if (this.csrf.current !== null) {
       this.csrf.current.value = this.props.remote.getCsrfToken();
     }
   }

   public launchEmptySession() {
     this.launchProjectSession(null);
   }

   public resumeSession(session: ISession) {
     console.log(session);
   }

   private launchProjectSession(project: IRecentProject | null) {
     const model = this.props.display.model;

     const projectId = model.empty_project_id;

     console.log(project, projectId);
   }
}
