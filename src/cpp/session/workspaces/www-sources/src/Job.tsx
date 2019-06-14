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
    const href = window.location.pathname + "?job=" + encodeURIComponent(job.id);
    return (
      <div className="listItem">
        <div className="itemImage jobR" />
        <div className="itemDetails">
          <div className="itemHeader">
            <a className="itemTitle" href={href} title={job.name}>{job.name}</a>
          </div>
        </div>
        <div className="itemMeta">
          <div className="itemInfo">
            <div className="statusTag {job.status}" />
          </div>
        </div>
        <div className="itemInfo">
          <span className="label uppercased">last update:</span>
          {job.lastUpdateTime}
        </div>
      </div>
    );
  }
}
