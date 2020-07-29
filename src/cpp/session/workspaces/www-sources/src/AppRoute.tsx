/*
 * AppRoute.tsx
 *
 * Copyright (C) 2020 by RStudio, PBC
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
import App from './App';
import JobPage from './JobPage';

class AppRoute extends React.Component <{}, {}> {
   public render() {

      // Read querystring parameters
      let job: string | null = null;
      let resumeSession : string | null = null;
      let projectId : string | null = null;
      const values = window.location.search.substring(1).split("&");
      for (const value of values) {
         const parsed = value.split("=");
         if (parsed[0] === "job" && parsed.length > 1) {
            job = decodeURIComponent(parsed[1]);
            continue;
         } else if (parsed[0] === "resumeSession" && parsed.length > 1) {
            resumeSession = decodeURIComponent(parsed[1]);
            continue;
         } else if (parsed[0] === "projectId" && parsed.length > 1) {
            projectId = decodeURIComponent(parsed[1]);
         }
      }

      if (job === null) {
         // No job querystring parameter specified; render homepage or rdplaunch page
         let page = "home";
         if (window.location.pathname.search("rdplaunch.htm") !== -1) {
            page = "rdplaunch";
         }
         
         return <App page={page} resumeSession={resumeSession} projectId={projectId}/>
      } else {
         // Load requested job
         return <JobPage id={job} />
      }
   }
}

export default AppRoute
