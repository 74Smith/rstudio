/*
 * JobDetails.tsx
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

interface IJobDetailsProps {
   job: IJob;
}

export default class Session extends React.Component <IJobDetailsProps, {}> {

   constructor(props: any) {
      super(props);
   }

   public render() {
      const job = this.props.job;
      const tags = job.tags.map((s: string): JSX.Element => {
         return <span className="tag" key={s}>{s}</span>
      });

      return (
         <div className="job-details">
            <div className={"job-status " + job.status}>{job.status}</div>
            <h3>{job.name}</h3>
            <p>{tags}</p>
            <table>
               {job.container && job.container.image &&
                  <tr>
                     <th>Image</th>
                     <td>{job.container.image}</td>
                  </tr>
               }
               <tr>
                  <th>Working Dir</th>
                  <td>{job.workingDirectory}</td>
               </tr>
               <tr>
                  <th>Command</th>
                  <td>{job.command}</td>
               </tr>
            </table>
         </div>
      );
   }
}
