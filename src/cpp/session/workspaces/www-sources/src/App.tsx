/*
 * App.tsx
 *
 * Copyright (C) 2022 by RStudio, PBC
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

import React from 'react';
import DisplayModel from './client/DisplayModel';
import Homepage from './Homepage';
import LoadSpinner from './LoadSpinner';
import Model from './client/Model';
import RdpLaunch from './RdpLaunch';
import CSSLoader from './CSSLoader';
import { DEVELOPMENT } from './dev_switch';

interface IAppProps {
   page: string;
   resumeSession: string | null;
   projectId: string | null;
   model?: Model;
 }

interface IAppState {
   display: DisplayModel | null;
   transitioning: string[];
}

class App extends React.Component <IAppProps, IAppState> {
   private model: Model;
   private page: string;
   private resumeSession: string | null;
   private projectId: string | null;

   constructor(props: IAppProps) {
     super(props);
     this.model = props.model || new Model();
     if (!!DEVELOPMENT) {
       window.client = this.model;
     } else {
       window.downloadModel = () => { this.model.downloadModelContents(); };
     }
     this.page = props.page;
     this.resumeSession = props.resumeSession;
     this.projectId = props.projectId;
     this.state = {
       display: null,
       transitioning: []
     };
   }

   /**
    * Top-level render method for the RStudio Workbench homepage
    */
   public render() {
     const onTransition = (sessionIds: string[]) => {
       this.setState({ transitioning: sessionIds });
     };
     return (
       <>
         <CSSLoader />
         { this.state.display === null ? (
           <LoadSpinner />
         ) : this.page === 'home' ? (
           <Homepage
             display={ this.state.display }
             remote={ this.model }
             transitioning={ this.state.transitioning }
             onTransition={ onTransition }
             resumeSession={ this.resumeSession }
             projectId={ this.projectId }
           />
         ) : (
           <RdpLaunch
             display={ this.state.display }
             remote={ this.model }
             transitioning={ this.state.transitioning }
             onTransition={ onTransition }
           />
         ) }
       </>
     );
   }

   public componentDidMount() {
     // Begin polling the model for data
     this.model.beginPoll((display: DisplayModel, updatedSessions: string[]) => {

       // When data is received, update our state
       this.setState(() => {
         let transitioning = this.state.transitioning;

         if (updatedSessions.length === 0) {
           // If this update doesn't pertain to a particular set of sessions, clear the
           // transitional state of all sessions
           transitioning = [];
         } else {
           // Keep only the sessions that weren't updated
           transitioning = transitioning.filter((s: string) => {
             return updatedSessions.findIndex((u: string) => {
               return u === s;
             }) === -1;
           });

           // if one of the updated sessions was a non-RStudio session, we need to forcefully 
           // repoll the model - this is because workspaces will not automatically send the 
           // latest model if a Job Launcher job is quit - this is only done when an RStudio 
           // session on disk is destroyed
           const externalWorkbenchUpdated = 
                  display.model.sessions.find(elem => elem.workbench !== 'RStudio' && 
                     updatedSessions.find(id => id === elem.id) !== undefined) !== undefined;
           if (externalWorkbenchUpdated) {
             this.model.reloadModelNow();
           }
         }
   
         return { 
           'display': display,
           'transitioning': transitioning 
         };
       });
     });
   }
}

export default App;
