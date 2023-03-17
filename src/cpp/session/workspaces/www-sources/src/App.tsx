/*
 * App.tsx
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

import React from 'react';
import DisplayModel from './client/DisplayModel';
import Homepage from './homepage/Homepage';
import LoadSpinner from './LoadSpinner';
import HomepageClient from './client/HomepageClient';
import RdpLaunch from './RdpLaunch';
import CSSLoader from './CSSLoader';
import { DEVELOPMENT } from './dev_switch';
import { ServerDisconnectModal } from './alerts/ServerDisconnectAlert';
import { RStudio } from './client/Workbenches';

interface IAppProps {
   page: string;
   resumeSession: string | null;
   projectId: string | null;
   client?: HomepageClient;
 }

interface IAppState {
   display: DisplayModel | null;
}

class App extends React.Component <IAppProps, IAppState> {
   private client: HomepageClient;
   private page: string;
   private resumeSession: string | null;
   private projectId: string | null;

   constructor(props: IAppProps) {
     super(props);
     this.client = props.client || new HomepageClient();

     if (!!DEVELOPMENT) {
       window.client = this.client;
     } else {
       window.downloadModel = () => { this.client.downloadModelContents(); };
     }

     this.page = props.page;
     this.resumeSession = props.resumeSession;
     this.projectId = props.projectId;
     this.state = { display: null };
   }

   /**
    * Top-level render method for the RStudio Pro Workbench homepage
    */
   public render() {
     return (
       <>
         <CSSLoader />
         { this.state.display === null ? (
           <LoadSpinner />
         ) : this.page === 'home' ? (
           <Homepage
             display={ this.state.display }
             client={ this.client }
             resumeSession={ this.resumeSession }
             projectId={ this.projectId }
           />
         ) : (
           <RdpLaunch
             display={ this.state.display }
             remote={ this.client }
           />
         ) }
         <ServerDisconnectModal client={ this.client }/>
       </>
     );
   }

   public componentDidMount() {
     // Begin polling the model for data
     this.client.beginPoll((display: DisplayModel, updatedSessions: string[]) => {

       // When data is received, update our state
       this.setState(() => {
         if (updatedSessions.length !== 0) {
           // if one of the updated sessions was a non-RStudio Pro session, we need to forcefully 
           // repoll the model - this is because workspaces will not automatically send the 
           // latest model if a Job Launcher job is quit - this is only done when an RStudio Pro
           // session on disk is destroyed
           const externalWorkbenchUpdated = 
                  display.model.sessions.find(elem => elem.workbench !== RStudio && 
                     updatedSessions.find(id => id === elem.id) !== undefined) !== undefined;
           if (externalWorkbenchUpdated) {
             this.client.reloadModelNow();

           }
         }
   
         return { display };
       });
     });
   }
}

export default App;
