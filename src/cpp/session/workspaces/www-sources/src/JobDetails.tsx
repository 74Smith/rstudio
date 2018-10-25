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
         return <span className="tag" key={s}><span className="glyphicon glyphicon-tag" />{s}</span>
      });
      const limits = job.resourceLimits.map((r: ResourceLimit): JSX.Element => {
         return (
            <span className="limit" key={r.type}>
             {r.type}: {r.value}
            </span>);
      });
      const queues = job.queues ? job.queues.join(", ") : "";

      return (
         <div className="job-details">
            <div className={"job-status " + job.status}>{job.status}</div>
            <h3>{job.name}</h3>
            <p>{tags}</p>
            <table>
               {job.cluster && 
                  <tr>
                     <th>Cluster</th>
                     <td>{job.cluster}</td>
                  </tr>
               }
               {typeof(job.exitCode) === "number" && 
                  <tr>
                     <th>Exit Code</th>
                     <td>{job.exitCode}</td>
                  </tr>
               }
               {job.statusMessage && 
                  <tr>
                     <th>Status</th>
                     <td>{job.statusMessage}</td>
                  </tr>
               }
               {job.container && job.container.image &&
                  <tr>
                     <th>Image</th>
                     <td>{job.container.image}</td>
                  </tr>
               }
               <tr>
                  <th>Submission Time</th>
                  <td>{job.submissionTime}</td>
               </tr>
               {job.workingDirectory && 
                  <tr>
                     <th>Working Dir</th>
                     <td>{job.workingDirectory}</td>
                  </tr>
               }
               {job.command && 
                  <tr>
                     <th>Command</th>
                     <td><code>{job.command}</code></td>
                  </tr>
               }
               {job.exe && 
                  <tr>
                     <th>Executable</th>
                     <td><code>{job.exe}</code></td>
                  </tr>
               }
               {job.args && 
                  <tr>
                     <th>Arguments</th>
                     <td><code>{job.args.join(" ")}</code></td>
                  </tr>
               }
               {limits &&
                  <tr>
                     <th>Limits</th>
                     <td>{limits}</td>
                  </tr>
               }
               {queues && 
                  <tr>
                     <th>Queues</th>
                     <td>{queues}</td>
                  </tr>
               }
            </table>
         </div>
      );
   }
}
