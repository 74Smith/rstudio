/*
 * AbnormalExits.tsx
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
import JobList from '../jobs/JobList';
import React, { useState } from 'react';
import alert from './Alerts';

import Modal, { IModalProps } from '../comps/Modal';
import HomepageClient from '../client/HomepageClient';

interface IAbnormalExitsProps extends IModalProps {
  client: HomepageClient
  jobs: IJob[]
}

export default function AbnormalExits({
  jobs,
  ...modalProps
}: IAbnormalExitsProps): JSX.Element {
  return (
    <Modal 
      { ...modalProps }
    >
      <div 
        style={ {
          overflow: 'auto',
          minHeight: 128,
          maxHeight: 'calc(100vh - 512px)'
        } }
      >
        <JobList jobs={ jobs } />      
      </div>
    </Modal>
  );
}

export function AbnormalExitsAlertAction({
  client,
  jobs
}: IAbnormalExitsProps): JSX.Element {

  const [ visible, setVisible ] = useState(false);

  return (
    <div>
      <button 
        className="btn btn-default"
        onClick={ () => {
          setVisible(true);
        } }
      >
        Details 
      </button>
      <AbnormalExits
        title={ `${jobs.length} Abnormal ${jobs.length > 1 ? 'Exits' : 'Exit'}` }
        jobs={ jobs }
        visible={ visible }
        client={ client }
        onDismiss={ () => { 
          setVisible(false); } 
        }
      />
    </div>
  );
}

export function showAbnormalExitsAlert(client: HomepageClient, jobs: IJob[]) {
  if (jobs.length) {
    // jobs have already been sorted, so the first is the most recent and the last is the oldest
    // split the jobs into workbench jobs vs session jobs
    // RSession jobs have a tag that is 'rstudio-r-session'

    const sessionJobs: IJob[] = []; 
    const workbenchJobs: IJob[] = []; 

    for (const job of jobs) {
      job.tags.includes('rstudio-r-session') ? sessionJobs.push(job) : workbenchJobs.push(job);
    }

    const startDate = new Date(jobs[jobs.length - 1].lastUpdateTime);
    const endDate = new Date(jobs[0].submissionTime);
    const startTime = `${startDate.toLocaleDateString()}, ${startDate.toLocaleTimeString()}`;
    const endTime = `${endDate.toLocaleDateString()}, ${endDate.toLocaleTimeString()}`;

    const plural = jobs.length > 1;

    let description = '';

    if (sessionJobs.length) {
      const sessionPlural = sessionJobs.length > 1;
      description += `${sessionJobs.length} ${sessionPlural ? 'Sessions' : 'Session'}`;
    }

    if (workbenchJobs.length) {
      const workbenchPlural = workbenchJobs.length > 1;
      if (description) { description += ' and '; }
      description += `${workbenchJobs.length} ${workbenchPlural ? 'Workbench Jobs' : 'Workbench Job'}`;
    }

    description += ' exited abnormally'
    + (plural ? ` between\n${startTime} and\n ${endTime}.` : ` at\n${startTime}`);
    alert({
      title: `Abnormal ${plural ? 'Exits' : 'Exit'} Found`, 
      description,
      type: 'warn',
      actions: [ 
        <AbnormalExitsAlertAction 
          key='exits'
          client={ client }
          jobs={ jobs }
        /> 
      ],
      onDismiss: () => {
        client.dismissAbnormalExits(); 
      }
    }, 'abnormal-exits');
  }
}
