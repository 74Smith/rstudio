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
import Modal from './Modal';
import { IModalProps } from './Modal';
import Model from './Model';
import Session from './Session';

interface IAppState {
   sessions: ISession[];
   select_all: boolean;
   username: string;
}

interface IAppProps {
   empty: boolean;
}

class App extends React.Component <IAppProps, IAppState> {
   private model: Model;

   constructor(props: any) {
      super(props);
      this.model = new Model();

      this.state = {
         select_all: false,
         sessions: [],
         username: ""
      }

      this.killSessions = this.killSessions.bind(this);
   }

   public render() {
      const sessions = this.state.sessions.map((s):JSX.Element => {
         return (
            <Session session={s} key={s.id} /> )
      });
      return (
         <div id="view" className="container">
            <form method="post" action="../../../auth-sign-out">
              <input type="hidden" name="csrf-token" id="csrf-token"/>
              <div className="header-box">
                <img className="logo-image" src="images/rstudio-logo.png" />
                <span className="username">
                 { this.state.username }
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
                  <button className="task-tools select-all" name="task-tools" onClick={this.toggleSelectAll}> Select All <input type="checkbox" id="select-all" onClick={this.applySelectAll} /></button>
               </div>
            </div>
            <div className="row task-list">
               {sessions}
            </div>
            <div id="dialogHost" />
        </div>
      );
   }

   public applySelectAll() {
      return;
   }

   public toggleSelectAll() {
      return;
   }
   
   public launchEmptySession() {
      return;
   }

   public suspendSessions() {
      return;
   }

   public shutdownSessions() {
      return;
   }

   public killSessions() {
      const dismiss = (accepted: boolean) => {
         if (accepted) {
            alert("Good... good.");
         } else {
            alert("Maybe next time");
         }
      };
      this.confirmDialog({
         acceptText: "Proceed anyway",
         cancellable: true,
         contents: "Please, for the love of all that is good, don't do this.",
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

   public componentDidMount() {
      this.model.beginPoll((model: IModel) => {
         this.setState({ 
            sessions: model.sessions,
            username: model.username 
         });
      });
   }
}

export default App;
