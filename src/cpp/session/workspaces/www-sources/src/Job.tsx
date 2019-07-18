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
    this.navigate = this.navigate.bind(this);
  }

  public render() {
    const job = this.props.job;
    const href = window.location.pathname + "?job=" + encodeURIComponent(job.id);
    const truncName = job.name.substring(0, Math.min(job.name.length, 24));

    return (
      <div className="listItem navigable" onClick={this.navigate}>
        <div className="itemImage jobR" />
        <div className="itemDetails">

          <div className="itemHeader">
            <a className="itemTitle" href={href} title={job.name}>{truncName}</a>
          </div>

          <div className="itemMeta">
          
            <div className="itemInfo">
              <div className={`statusTag ${job.status.toLowerCase()}`}>
                <span className="uppercased">{job.status}</span>
              </div>
            </div>

            <div className="itemInfo">
              <span className="chunk">
                <span className="label uppercased">submitted:</span>
                {job.submissionTime}
              </span>
              <span className="chunk">
                <span className="label uppercased">cluster:</span>
                {job.cluster}
              </span>
            </div>

          </div>

        </div>
      </div>
    );
  }

  public navigate(e:any) {
    const job = this.props.job;
    const href = window.location.pathname + "?job=" + encodeURIComponent(job.id);
    window.location.href = href;
  }
}
