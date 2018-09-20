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
import Session from './Session';

interface IAppState {
   sessions: ISession[];
   select_all: boolean;
}

interface IAppProps {
   empty: boolean;
}

class App extends React.Component <IAppProps, IAppState> {
   constructor(props: any) {
      super(props);

      this.state = {
         select_all: false,
         sessions: []
      }
   }

   public render() {
      const sessions = this.state.sessions.map((s):JSX.Element => {
         return (
            <Session session={s} key={s.id} /> )
      });
      return (
        <div>
           <h1>RStudio Server</h1>
           <div>{sessions}</div>
        </div>
      );
   }

   public componentDidMount() {
      const xhr = new XMLHttpRequest();
      xhr.open('get', 'model?timestamp=0');
      xhr.onload = evt => {
         let result: IModel;

         // Parse the result
         try {
            result = JSON.parse(xhr.responseText);
            this.setState({ sessions: result.sessions });
         } catch (e) {
            // TODO: log error
            return;
         }

         // If it looks like an error, show the error
         if (result.hasOwnProperty("error")) {
            // TODO: show error
            return;
         }
      }
      xhr.onerror = evt => {
         // TODO: show error
      }
      xhr.send();
   }
}

export default App;
