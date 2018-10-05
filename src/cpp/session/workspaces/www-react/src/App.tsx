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
import './App.css';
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

   public render() {
      const onTransition = (sessionIds: string[]) => {
         this.setState({transitioning: sessionIds});
      };
      return this.state.display === null ?
         ( <div className="loading" /> ) :
         ( <Homepage display={this.state.display} 
                     remote={this.model}
                     transitioning={this.state.transitioning}
                     onTransition={onTransition}/> ) 
   }

   public componentDidMount() {
      this.model.beginPoll((display: DisplayModel) => {
         this.setState({ 
            "display": display,
            "transitioning": []
         });
      });
   }
}

export default App;
