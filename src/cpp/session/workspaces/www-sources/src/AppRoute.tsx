/*
 * AppRoute.tsx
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
import App from './App';
import JobPage from './jobs/JobPage';

class AppRoute extends React.Component {
  public render() {

    // Read querystring parameters
    const searchParams = new URLSearchParams(window.location.search);
    const job = searchParams.get('job');
    const auditedJob = searchParams.get('auditedJob');
    const resumeSession = searchParams.get('resumeSession');
    const projectId = searchParams.get('projectId');

    if (window.location.search && job === null && auditedJob === null) {
      // strip off the url search parameters like resumeSession now that we have parsed them
      // this prevents potential navigation loops later from redirects
      // for the job details page, leave the job query param so refresh on that page works.
      //
      // if a page performs a "go back" navigation, it will land on the homepage
      // with no search parameters, which will stop it from attempting to navigate
      window.history.replaceState({}, '', window.location.toString().slice(0, -(window.location.search.length)));
    }

    if (job) {
      // Load requested job
      return (
        <JobPage id={ job } audited={ false } />
      );
    } else if (auditedJob) {
      // Load requested audited job
      return (
        <JobPage id={ auditedJob } audited={ true } />
      );
    } else {
      // No job querystring parameter specified; render homepage or rdplaunch page
      let page = 'home';
      if (window.location.pathname.search('rdplaunch.htm') !== -1) {
        page = 'rdplaunch';
      }

      return  (
        <App page={ page } resumeSession={ resumeSession } projectId={ projectId }/>
      );
    } 
  }
}

export default AppRoute;
