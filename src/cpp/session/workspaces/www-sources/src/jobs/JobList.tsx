/*
 * JobList.tsx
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
import React, { useCallback } from 'react';

import JobDetails from './JobDetails';

interface IJobListProps {
   jobs: IJob[];
   focus?: IJob;
}

export default function JobList({
  jobs,
  focus
} :IJobListProps): JSX.Element {

  const onRef = useCallback((el: HTMLDivElement | null) => {
    if (!el || !focus) { return; }

    const targetJob = jobs.find(job => job.id === focus.id); 
    if (!targetJob) { return; }

    const targetListElement = el.querySelector(`[data-job-id="${targetJob.id}"]`) as HTMLDivElement;
    if (!targetListElement) { return; }

    el.scrollTo({ top: targetListElement.offsetTop - 22, behavior: 'smooth' });
  }, [ focus, jobs ]);

  return <div 
    ref={ onRef }
    className="job-list"
    style={ {
      minHeight: 128,
      maxHeight: 'calc(100vh - 512px)',
      overflow: 'auto'
    } }
  >
    { jobs.map(job => {
      return <JobDetails 
        key={ job.id } 
        job={ job } 
        embedded={ true } 
        audited={ false }
        auditedJobId={ null }
        model={ null }
      />;
    }) } 
  </div>;
}
