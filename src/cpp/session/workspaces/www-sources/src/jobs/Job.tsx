/*
 * Job.tsx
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

import { IJob } from '../client/Interface';
import React from 'react';
import { getTruncatedString } from '../utils';
import { jobStatus } from '../client/Status';
import StatusIndicator from '../comps/StatusIndicator';
import { openJobDetails } from '../client/Navigation';

import auditedIcon from '../images/jobAudited.svg';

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

    const status = jobStatus(job);

    const isAudited = job.tags.includes('pwb-audited-job:true');

    return (
      <div
        role="listitem"
        aria-label={ job.name }
        className="listItem navigable"
        onClick={ this.navigate }
      >
        <div className="itemImage jobR" />
        <div className="itemDetails">
          <div className="itemHeader">
            <a className="itemTitle" href="#" title={ job.name }>
              { truncName }
            </a>
          </div>

          <div className="itemMeta">
            <div className={`itemInfo ${isAudited ? 'audited' : ''}`}>
              <StatusIndicator status={status} />
              {isAudited && (
                <svg
                  viewBox="0 0 16 16"
                  style={{
                    height: '1.75em',
                    width: '1.75em',
                    fill: 'var(--black)',
                  }}
                >
                  <use href={`${auditedIcon}#audited`} />
                </svg>
              )}
            </div>
            <div className="itemInfo">
              <span className="chunk uppercased">
                <span className="label">
                  submitted: { job.formatted.get('submissionTime') }
                </span>
              </span>
              <span className="chunk uppercased">
                <span className="label">cluster: { job.cluster }</span>
              </span>
            </div>
          </div>
        </div>
      </div>
    );
  }

  // only have one job window open at a time, this breaks down if they navigate away
  // but it works well enough otherwise
  public navigate(e: React.MouseEvent<HTMLElement>) {
    openJobDetails(this.props.job);
    e.stopPropagation();
  }
}
