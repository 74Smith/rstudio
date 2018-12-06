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
import DisplayModel from './DisplayModel';
import Homepage from './Homepage';
import Model from './Model';

interface IAppState {
   display: DisplayModel | null,
   transitioning: string[]
}

class App extends React.Component <{}, IAppState> {
   private model: Model;

   constructor(props: any) {
      super(props);
      this.model = new Model();

      this.state = {
         display: null,
         transitioning: []
     }
   }

   /**
    * Top-level render method for the server homepage
    */
   public render() {
      const onTransition = (sessionIds: string[]) => {
         this.setState({transitioning: sessionIds});
      };
      return this.state.display === null ?
         ( <div className="loading">
              <img src="images/spinner.png" className="spinner" />
              <p>Loading</p>
           </div>) :
         ( <Homepage display={this.state.display} 
                     remote={this.model}
                     transitioning={this.state.transitioning}
                     onTransition={onTransition}/> ) 
   }

   public componentDidMount() {
      // Begin polling the model for data
      this.model.beginPoll((display: DisplayModel, updatedSessions: string[]) => {

         // When data is received, update our state
         this.setState((state, props) => {
            let transitioning = this.state.transitioning;

            if (updatedSessions.length === 0) {
               // If this update doesn't pertain to a particular set of sessions, clear the
               // transitional state of all sessions
               transitioning = [];
            } else {
               // Keep only the sessions that weren't updated
               transitioning = transitioning.filter((s: string) => {
                  return updatedSessions.findIndex((u: string) => {
                     return u === s
                  }) === -1;
               });
            }
   
            return { 
               "display": display,
               "transitioning": transitioning 
            }
         });
      });
   }
}

export default App;
