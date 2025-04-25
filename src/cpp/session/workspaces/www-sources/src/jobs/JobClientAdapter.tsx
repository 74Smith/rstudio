/*
 * JobClientAdapter.tsx
 *
 * Copyright (C) 2025 by Posit Software, PBC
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


import {
  IJobOutput,
  IAuditedJobResult,
  IJobResourceUtilization,
  IJobResult,
  IJobStatusUpdate,
  IAuditDetailsResult,
} from '../client/Interface';

import HomepageClient from '../client/HomepageClient';


export default class JobClientAdapter {
  private client: HomepageClient;
  private isAudited: boolean;

  public constructor(isAudited: boolean = false) {
      this.client = new HomepageClient();
      this.isAudited = isAudited;
  }

  public getJob(id: string, onSuccess: (result: IJobResult) => void, onError: (error: string) => void) {
    if (this.isAudited) {
      const wrappedOnSuccess = (auditedResult: IAuditedJobResult) => {
        const jobResult: IJobResult = {
          job: auditedResult.audited_job,
        };
        onSuccess(jobResult);
      };
      this.client.getAuditedJob(id, wrappedOnSuccess, onError);
    } else {
      this.client.getJob(id, onSuccess, onError);
    }
  }

  public startJobStatusStream(jobId: string, callback: ((update: IJobStatusUpdate) => void) | null) {
    if (this.isAudited) { 
      this.client.startAuditedJobStatusStream(jobId, callback);
    } else {
      this.client.startJobStatusStream(jobId, callback);
    }
  }

  public startJobOutputStream(jobId: string, callback: (output: IJobOutput) => void, closeCallback: () => void) {
    if (this.isAudited) { 
      this.client.startAuditedJobOutputStream(jobId, callback, closeCallback);
    } else {
      this.client.startJobOutputStream(jobId, callback, closeCallback);
    }
  }

  public startJobResourceStream(jobId: string, callback: (resources: IJobResourceUtilization) => void) {
    if (this.isAudited) { 
      this.client.startAuditedJobResourceStream(jobId, callback);
    } else {
      this.client.startJobResourceStream(jobId, callback);
    }
  }

  public getAuditedJobDetails(
    auditedJobId: string,
    onSuccess: (result: IAuditDetailsResult) => void,
    onError: (error: string) => void
  ): void {
    if (this.isAudited) {
      this.client.getAuditedJobDetails(auditedJobId, onSuccess, onError);
    } else {
      // If not an audited job, return nothing
      onError('This is not an audited job. No details available.');
    }
  }

  public endJobOutputStream() {
    this.client.endJobOutputStream();
  }

  public endJobResourceStream() {
    this.client.endJobResourceStream();
  }

  public endJobStatusStream() {
    this.client.endJobStatusStream();
  }

  public setOutputStreamIdleTimeout(timeout: number) {
    this.client.setOutputStreamIdleTimeout(timeout);
  }

  public async downloadAuditDetails(
    auditedJobId: string
  ) {
    return this.client.downloadAuditDetails(auditedJobId);
  }

}
