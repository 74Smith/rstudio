import React from 'react';
import { IModel } from '../client/Interface';
import Job from '../jobs/Job';

export interface HomepageJobsProps {
  model: IModel
  jobShow: string
  onSetJobShow: (evt: React.ChangeEvent<HTMLInputElement>) => void
}

export function HomepageJobs(props: HomepageJobsProps): JSX.Element | null {
  const { model, jobShow, onSetJobShow } = props;

  const sortedActiveJobs = model.active_jobs.sort((a, b) => {
    return new Date(b.submissionTime).getTime() - new Date(a.submissionTime).getTime();
  });
  const activeJobs = sortedActiveJobs.map(job => {
    return <Job job={ job } key={ job.id } />;
  });

  const sortedCompletedJob = model.completed_jobs.sort((a, b) => {
    return new Date(b.submissionTime).getTime() - new Date(a.submissionTime).getTime();
  });
  const completedJobs = sortedCompletedJob.map(job => {
    return <Job job={ job } key={ job.id } />;
  });

  return !(model.has_active_jobs || model.has_completed_jobs) ? null : (
    <div id="jobsList" className="section extraMarginBottom">
      <div className="flexSpaceBetween flexAlignBaseline">
        <div className="sectionTitle flex">
          <div id="jobsRadioGroupLabel" role="heading" aria-level={ 2 }>
            Workbench Jobs
          </div>
        </div>
        <div role="radiogroup" aria-labelledby="jobsRadioGroupLabel">
          <input
            id="currentJobsRadio"
            className="jobsRadioInput"
            type="radio"
            name="jobsradio"
            value="current"
            onChange={ onSetJobShow }
            checked={ jobShow === 'current' }
          />
          <label
            id="currentJobsRadioLabel"
            className="jobsRadioLabel"
            htmlFor="currentJobsRadio"
          >
            Current
          </label>
          <input
            id="completedJobsRadio"
            className="jobsRadioInput"
            type="radio"
            name="jobsradio"
            value="completed"
            onChange={ onSetJobShow }
            checked={ jobShow === 'completed' }
          />
          <label
            id="completedJobsRadioLabel"
            className="jobsRadioInput"
            htmlFor="completedJobsRadio"
          >
            Completed
          </label>
        </div>
      </div>
      {
        jobShow === 'current' ? (
          <div role="list" aria-labelledby="jobsRadioGroupLabel">
            { activeJobs }
          </div>
        ) : (
          <div role="list" aria-labelledby="jobsRadioGroupLabel">
            { completedJobs }
          </div>
        )
      }
    </div>
  );
}
