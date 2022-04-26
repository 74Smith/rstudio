import { IJob } from './client/Interface';
import JobList from './JobList';
import React, { useState } from 'react';
import alert from './Alerts';

import Modal, { IModalProps } from './comps/Modal';
import HomepageClient from './client/HomepageClient';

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

  const jobText = jobs.length > 1 ? 'Jobs' : 'Job';

  return (
    <div>
      <button 
        className="btn btn-default"
        onClick={ () => {
          setVisible(true);
        } }
      >
        { `View ${jobs.length} ${jobText}` }
      </button>
      <AbnormalExits
        title={ `${jobs.length} Abnormally-exited ${jobText}` }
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
    const startDate = new Date(jobs[jobs.length - 1].lastUpdateTime);
    const endDate = new Date(jobs[0].submissionTime);
    const startTime = `${startDate.toLocaleDateString()}, ${startDate.toLocaleTimeString()}`;
    const endTime = `${endDate.toLocaleDateString()}, ${endDate.toLocaleTimeString()}`;
    const plural = jobs.length > 1;
    const description = `${plural ? jobs.length + ' jobs' : 'A job'} exited abnormally`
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
