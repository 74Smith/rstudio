/*
 * Job.tsx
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

interface IJobProps {
   job: IJob;
}

export default class Job extends React.Component <IJobProps, {}> {

   constructor(props: any) {
      super(props);
   }

   public render() {
      const job = this.props.job;
      return (
        <div className="col-md-4 col-xs-6">
          <div className="job task {{status}}">
            <img src="images/job-icon.png" className="task-icon" />
            <span className="task-header task-path-display" title={job.name}>
             {{name}}
            </span>
            <span className="task-info {{^label}}no-label{{/label}}">
              <div className="status">{job.status}</div>
              <div>
                {job.lastUpdateTime}
              </div>
            </span>
          </div>
        </div>);
   }
}
