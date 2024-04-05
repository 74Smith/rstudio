/*
 * SessionInfo.tsx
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

import { 
  IJob,
  ISession
} from '../client/Interface';
import React from 'react';
import { useState, useEffect } from 'react';

import JobList from '../jobs/JobList';
import HomepageClient from '../client/HomepageClient';
import { GetSessionJobsEvent, LoadModelEvent } from '../client/Events';
import SessionDetails from './SessionDetails';
import Modal, { IModalProps } from '../comps/Modal';
import TabPanel, { Tab } from '../comps/TabPanel';

export interface ISessionInfoProps extends IModalProps {
   session?: ISession;
   job?: IJob;
   remote: HomepageClient;
}

export default function SessionInfo({
  session: propSession,
  job,
  remote,
  visible,
  ...modalProps
}: ISessionInfoProps): JSX.Element {

  const [ jobs, setJobs ] = useState<Array<IJob>>(propSession?.jobs || []);
  const [ jobError, setJobError ] = useState('');
  const [ session, setSession ] = useState(propSession);

  useEffect(() => {
    if (!visible) { return; }
    if (!propSession) { return; }

    const onGetSessionJobs = (evt: Event) => {
      const { session, jobs } = (evt as GetSessionJobsEvent);
      if (session.id !== propSession.id) { return; }
      setJobs(jobs);
    };

    const getSessionJobs = () => {
      remote.getSessionJobs(
        propSession,
        () => { /* noop */ },
        (error: string) => {
          if (!visible) { return; }
          setJobs([]);
          setJobError(error);
        }
      );
    };

    const onLoadModel = (evt: Event) => {
      const sessions = (evt as LoadModelEvent).model.sessions;
      const session = sessions.find(session => session.id === propSession.id);
      if (session) { 
        setSession(session); 
        getSessionJobs();
      }
    };

    remote.addEventListener('load-model', onLoadModel);
    remote.addEventListener('get-session-jobs', onGetSessionJobs);

    setSession(propSession);
    setJobs(propSession.jobs);
    getSessionJobs();

    return () => {
      remote.removeEventListener('load-model', onLoadModel);
      remote.removeEventListener('get-session-jobs', onGetSessionJobs);
    };

  }, [ remote, propSession, visible ]);

  if (!session) {
    return (
      <Modal { ...{ ...modalProps, visible, title: 'Session' } }/>
    );
  }

  return (
    <Modal 
      autoFocus={ false }
      { 
        ...{ 
          ...modalProps, visible, title: session?.display_name || 'Session' 
        }
      } 
    >
      { !jobs.length && <SessionDetails remote={ remote } session={ session } /> }
      { !!jobs.length && (
        <TabPanel
          { ...!!job && { activeTab: 'Launcher' } }
        >
          <Tab 
            title="Session"
          >
            <SessionDetails remote={ remote } session={ session } />
          </Tab>
          <Tab title="Launcher Diagnostics" index="Launcher">
            { jobError && <span className="error">{ jobError }</span> }
            <JobList jobs={ jobs } focus={ job }/>
          </Tab>
        </TabPanel>
      ) }
    </Modal>
  );
}
