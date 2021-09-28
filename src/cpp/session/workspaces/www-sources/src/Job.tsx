/*
 * Job.tsx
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
import { getTruncatedString } from "./utils";

interface IJobProps {
   job: IJob;
}

export default class Job extends React.Component<IJobProps> {
   constructor(props: IJobProps) {
      super(props);
      this.navigate = this.navigate.bind(this);
   }

   public render() {
      const job = this.props.job;
      const truncName = getTruncatedString(job.name);

      return (
         <div
            role="listitem"
            aria-label={job.name}
            className="listItem navigable"
            onClick={this.navigate}
         >
            <div className="itemImage jobR" />
            <div className="itemDetails">
               <div className="itemHeader">
                  <a className="itemTitle" href="#" title={job.name}>
                     {truncName}
                  </a>
               </div>

               <div className="itemMeta">
                  <div className="itemInfo">
                     <div className={`status-tag ${job.status.toLowerCase()}`}>
                        <span className="uppercased">{job.status}</span>
                     </div>
                  </div>

                  <div className="itemInfo">
                     <span className="chunk uppercased">
                        <span className="label">
                           submitted: {job.formatted.get("submissionTime")}
                        </span>
                     </span>
                     <span className="chunk uppercased">
                        <span className="label">cluster: {job.cluster}</span>
                     </span>
                  </div>
               </div>
            </div>
         </div>
      );
   }

   // only have one job window open at a time, this breaks down if they navigate away
   // but it works well enough otherwise
   public navigate(e: React.MouseEvent<HTMLDivElement>) {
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
