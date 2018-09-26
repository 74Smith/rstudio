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
import Homepage from './Homepage';
import Model from './Model';

interface IAppState {
   model: IModel | null,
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
         model: null
      }
   }

   public render() {
      return this.state.model === null ?
         ( <div className="loading">Loading</div> ) :
         ( <Homepage model={this.state.model} remote={this.model} /> ) 
   }

   public componentDidMount() {
      this.model.beginPoll((model: IModel) => {
         this.setState({ 
            "model": model
         });
      });
   }
}

export default App;
