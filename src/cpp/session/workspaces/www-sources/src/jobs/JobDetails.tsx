/*
 * JobDetails.tsx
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
import { jobStatus } from '../client/Status';
import { openJobDetails } from '../client/Navigation';
import { DownloadAuditDetailsButton } from './AuditDetails';
import JobClientAdapter from './JobClientAdapter';

interface IJobDetailsProps {
   job: IJob;
   embedded: boolean;
   audited: boolean;
   auditedJobId: string | null;
   model: JobClientAdapter | null;
}

export default class JobDetails extends React.Component<IJobDetailsProps> {
  constructor(props: IJobDetailsProps) {
    super(props);
    this.navigate = this.navigate.bind(this);
  }

  public render() {
    const job = this.props.job;
    const tags = job.tags.map((s, i): JSX.Element => {
      return (
        <span className="tag" key={ `${i}-${s}` }>
          <span className="glyphicon bi-tag-fill" />
          { s }
        </span>
      );
    });
    const limits = job.resourceLimits.map((r, i): JSX.Element => {
      return (
        <span className="limit" key={ `${i}-${r.type}` }>
          { r.type }: { r.value }
        </span>
      );
    });
    const constraints = job.placementConstraints.map((p, i): JSX.Element => {
      return (
        <span className="constraint" key={ `${i}-${p.name}` }>
          { p.name }: { p.value }
        </span>
      );
    });
    const queues = job.queues ? job.queues.join(', ') : '';
    const submitted = new Date(job.submissionTime);

    const status = jobStatus(job);
    const showDownloadButton = !this.props.embedded &&
      this.props.audited &&
      this.props.auditedJobId &&
      job.status.toLowerCase() === "finished";

    return (
      <div 
        className="job-details"
        data-job-id={ job.id }
      >
        <div className="job-status-badge" style={ { 
              display: 'flex',
              flexDirection: 'column',
              alignItems: 'flex-end'
        } }>
            <div
              className={ 'job-status ' + job.status }
              style={ { backgroundColor: status.color } }
            >
            { job.status }
            </div>
          { this.props.embedded && (
            <button 
              style={ { marginTop: '4px', fontSize: 'var(--font-regular)', alignSelf: 'stretch' } }
              className="btn btn-default"
              title={ `Job details for ${job.name}` } 
              onClick={ this.navigate }
            >
              Details <span className="glyphicon bi-window" />
            </button>
          ) }

          { showDownloadButton && this.props.model && (
            <DownloadAuditDetailsButton auditedJobId={ this.props.auditedJobId } model={ this.props.model } style={ { marginTop: '4px' } }/>
          ) }
        </div>

        <h3>{ job.name }</h3>
        <table>
          <tbody>
            { job.cluster ? (
              <tr>
                <th>Cluster</th>
                <td>{ job.cluster }</td>
              </tr>
            ) : null }
            { job.status ? (
              <tr>
                <th>Status</th>
                <td>
                  <span 
                    className="status-tag"
                    style={ { '--status-col': status.color } as React.CSSProperties }
                  >
                    <span className="status"></span>
                    { job.status }
                  </span>
                </td>
              </tr>
            ) : null }
            { typeof job.exitCode === 'number' ? (
              <tr>
                <th>Exit Code</th>
                <td>{ job.exitCode }</td>
              </tr>
            ) : null }
            { job.statusMessage ? (
              <tr>
                <th>Message</th>
                <td>{ job.statusMessage }</td>
              </tr>
            ) : null }
            { job.container && job.container.image ? (
              <tr>
                <th>Image</th>
                <td>{ job.container.image }</td>
              </tr>
            ) : null }
            <tr>
              <th>Submitted</th>
              <td>{ submitted.toLocaleString() }</td>
            </tr>
            { job.workingDirectory ? (
              <tr>
                <th>Working Dir</th>
                <td>{ job.workingDirectory }</td>
              </tr>
            ) : null }
            { job.command ? (
              <tr>
                <th>Command</th>
                <td>
                  <code>{ job.command }</code>
                </td>
              </tr>
            ) : null }
            { job.exe ? (
              <tr>
                <th>Executable</th>
                <td>
                  <code>{ job.exe }</code>
                </td>
              </tr>
            ) : null }
            { job.args ? (
              <tr>
                <th>Arguments</th>
                <td>
                  <code>{ job.args.join(' ') }</code>
                </td>
              </tr>
            ) : null }
            <tr>
              <th>Tags</th>
              <td>{ tags }</td>
            </tr>
            { limits && limits.length > 0 ? (
              <tr>
                <th>Limits</th>
                <td>{ limits }</td>
              </tr>
            ) : null }
            { constraints && constraints.length > 0 ? (
              <tr>
                <th>Constraints</th>
                <td>{ constraints }</td>
              </tr>
            ) : null }
            { queues ? (
              <tr>
                <th>Queues</th>
                <td>{ queues }</td>
              </tr>
            ) : null }
          </tbody>
        </table>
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
