/*
 * SessionInfo.tsx
 *
 * Copyright (C) 2022 by RStudio, PBC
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

import { 
  IJob,
  ISession,
  ISessionJobResult 
} from './client/Interface';
import React from 'react';
import { useState, useEffect } from 'react';

import JobList from './JobList';
import HomepageClient from './client/HomepageClient';
import SessionDetails from './SessionDetails';
import Modal, { IModalProps } from './comps/Modal';
import TabPanel, { Tab } from './comps/TabPanel';

export interface ISessionInfoProps extends IModalProps {
   session?: ISession;
   job?: IJob;
   remote: HomepageClient;
}

export default function SessionInfo({
  session,
  job,
  remote,
  ...modalProps
}: ISessionInfoProps): JSX.Element {

  const [ jobs, setJobs ] = useState<Array<IJob>>(session?.jobs || []);
  const [ jobError, setJobError ] = useState('');

  useEffect(() => {
    if (session && !remote) {
      if (Array.isArray(session.jobs)) {
        setJobs(
          session.jobs.sort((a: IJob, b: IJob) =>
            new Date(b.submissionTime) > new Date(a.submissionTime) ? 1 : -1
          )
        );
      }
      return;
    }

    if (!session) {
      return;
    }

    remote.getSessionJobs(
      session,
      (result: ISessionJobResult) => {
        setJobs(
          result.jobs.sort((a: IJob, b: IJob) =>
            new Date(b.submissionTime) > new Date(a.submissionTime) ? 1 : -1
          )
        );
      },
      (error: string) => {
        setJobs([]);
        setJobError(error);
      }
    );
  }, [ remote, session ]);

  if (!session) {
    return (
      <Modal { ...{ ...modalProps, title: 'Session' } }/>
    );
  }

  return (
    <Modal { ...{ ...modalProps, title: session?.display_name || 'Session' } }>
      { !session.jobs && <SessionDetails session={ session } /> }
      { session.jobs && (
        <TabPanel
          { ...!!job && { activeTab: 'Jobs' } }
        >
          <Tab 
            title="Session"
          >
            <SessionDetails session={ session } />
          </Tab>
          <Tab title="Jobs">
            { jobError && <span className="error">{ jobError }</span> }
            { jobs === null && <span className="loading">Loading jobs...</span> }
            { jobs !== null && <JobList jobs={ jobs } focus={ job }/> }
          </Tab>
        </TabPanel>
      ) }
    </Modal>
  );
}
