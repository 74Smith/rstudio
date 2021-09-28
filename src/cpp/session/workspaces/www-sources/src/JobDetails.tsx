/*
 * JobDetails.tsx
 *
 * Copyright (C) 2021 by RStudio, PBC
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

import { IJob } from "./client/Interface";
import * as React from "react";

interface IJobDetailsProps {
   job: IJob;
   embedded: boolean;
}

export default class JobDetails extends React.Component<IJobDetailsProps> {
   constructor(props: IJobDetailsProps) {
      super(props);
      this.navigate = this.navigate.bind(this);
   }

   public render() {
      const job = this.props.job;
      const tags = job.tags.map((s: string): JSX.Element => {
         return (
            <span className="tag" key={s}>
               <span className="glyphicon glyphicon-tag" />
               {s}
            </span>
         );
      });
      const limits = job.resourceLimits.map((r: ResourceLimit): JSX.Element => {
         return (
            <span className="limit" key={r.type}>
               {r.type}: {r.value}
            </span>
         );
      });
      const constraints = job.placementConstraints.map((p: PlacementConstraint): JSX.Element => {
         return (
            <span className="constraint" key={p.name}>
               {p.name}: {p.value}
            </span>
         );
      });
      const queues = job.queues ? job.queues.join(", ") : "";
      const submitted = new Date(job.submissionTime);
      const clazz = "task " + job.status;

      return (
         <div className="job-details">
            <div className="job-status-badge">
               <div className={"job-status " + job.status}>{job.status}</div>
               {this.props.embedded && (
                  <a href="#" title={job.name} onClick={this.navigate}>
                     Details <span className="glyphicon glyphicon-new-window" />
                  </a>
               )}
            </div>
            <h3>{job.name}</h3>
            <table>
               <tbody>
                  {job.cluster ? (
                     <tr>
                        <th>Cluster</th>
                        <td>{job.cluster}</td>
                     </tr>
                  ) : null}
                  {job.status ? (
                     <tr>
                        <th>Status</th>
                        <td>
                           <span className={clazz}>
                              <span className="status"></span>
                              {job.status}
                           </span>
                        </td>
                     </tr>
                  ) : null}
                  {typeof job.exitCode === "number" ? (
                     <tr>
                        <th>Exit Code</th>
                        <td>{job.exitCode}</td>
                     </tr>
                  ) : null}
                  {job.statusMessage ? (
                     <tr>
                        <th>Status</th>
                        <td>{job.statusMessage}</td>
                     </tr>
                  ) : null}
                  {job.container && job.container.image ? (
                     <tr>
                        <th>Image</th>
                        <td>{job.container.image}</td>
                     </tr>
                  ) : null}
                  <tr>
                     <th>Submitted</th>
                     <td>{submitted.toLocaleString()}</td>
                  </tr>
                  {job.workingDirectory ? (
                     <tr>
                        <th>Working Dir</th>
                        <td>{job.workingDirectory}</td>
                     </tr>
                  ) : null}
                  {job.command ? (
                     <tr>
                        <th>Command</th>
                        <td>
                           <code>{job.command}</code>
                        </td>
                     </tr>
                  ) : null}
                  {job.exe ? (
                     <tr>
                        <th>Executable</th>
                        <td>
                           <code>{job.exe}</code>
                        </td>
                     </tr>
                  ) : null}
                  {job.args ? (
                     <tr>
                        <th>Arguments</th>
                        <td>
                           <code>{job.args.join(" ")}</code>
                        </td>
                     </tr>
                  ) : null}
                  <tr>
                     <th>Tags</th>
                     <td>{tags}</td>
                  </tr>
                  {limits && limits.length > 0 ? (
                     <tr>
                        <th>Limits</th>
                        <td>{limits}</td>
                     </tr>
                  ) : null}
                  {constraints && constraints.length > 0 ? (
                     <tr>
                        <th>Constraints</th>
                        <td>{constraints}</td>
                     </tr>
                  ) : null}
                  {queues ? (
                     <tr>
                        <th>Queues</th>
                        <td>{queues}</td>
                     </tr>
                  ) : null}
               </tbody>
            </table>
         </div>
      );
   }

   // only have one job window open at a time, this breaks down if they navigate away
   // but it works well enough otherwise
   public navigate(e: React.MouseEvent<HTMLAnchorElement>) {
      const job = this.props.job;
      const href = window.location.pathname + "?job=" + encodeURIComponent(job.id);

      if (window.JOB_WINDOW_HANDLE == null || !window.JOB_WINDOW_HANDLE.location.href) {
         window.JOB_WINDOW_HANDLE = window.open(href, "_blank");
      } else {
         window.JOB_WINDOW_HANDLE.location.href = href;
      }

      e.stopPropagation();
   }
}
