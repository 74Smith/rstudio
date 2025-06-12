/*
 * DisplayModel.test.ts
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
  IModel,
  ISession,
  JSONPrimitive,
  Primitive
} from './Interface';
import DisplayModel from './DisplayModel';
import { createJob, createModel, createSession } from './DataFactories';
import { RStudio } from './Workbenches';

const job1: IJob = {
  'args' : [],
  'cluster' : 'Local',
  'command' : '',
  'environment' : [],
  'exe' : '',
  'host' : '',
  'id' : 'TG9jYWw6bHJZZTdkM0V3U1RYNVlLZUt4T0dxUT09',
  'lastUpdateTime' : '2018-12-07T22:25:17.599318Z',
  'name' : 'Session d5de8cfc78a317e3556d7 (jmcphers) - R Session',
  'placementConstraints' : [],
  'queues' : [],
  'resourceLimits' : [],
  'status' : 'Running',
  'stdin' : '',
  'submissionTime' : '2018-12-07T22:25:17.495590Z',
  'tags' : [
    'd5de8cfc78a317e3556d7',
    'd5de8cfc78a31',
    '7e3556d7',
    'rstudio-r-session',
    'rstudio-r-session-name:R Session',
    'rstudio-r-session-id:d5de8cfc78a317e3556d7'
  ],
  'user' : '',
  'workingDirectory' : '',
  formatted: new Map<string & keyof IJob, Primitive>()
};
job1.formatted.set('submissionTime', '1:30 PM');

const job2: IJob = {
  'args' : [],
  'cluster' : 'Local',
  'command' : '',
  'environment' : [],
  'exe' : '',
  'host' : '',
  'id' : 'TG9jYWw6ckpYTGVOOTUyNzZhUk5LcFg3UFJHdz09',
  'lastUpdateTime' : '2018-12-07T17:41:42.887701Z',
  'name' : 'Session d5de8cfc78a31461fe64b (jmcphers) - ~',
  'placementConstraints' : [],
  'queues' : [],
  'resourceLimits' : [],
  'status' : 'Finished',
  'stdin' : '',
  'submissionTime' : '2018-12-07T17:41:42.781464Z',
  'tags' : [
    'd5de8cfc78a31461fe64b',
    'd5de8cfc78a31',
    '461fe64b',
    'rstudio-r-session',
    'rstudio-r-session-name:~',
    'rstudio-r-session-id:d5de8cfc78a31461fe64b'
  ],
  'user' : '',
  'workingDirectory' : '',
  formatted: new Map<string & keyof IJob, Primitive>()
};
job2.formatted.set('submissionTime', '1:30 PM');

const session1: ISession = {
  activity_state: '',
  last_state_updated: 0,
  created: 1544221517472.000,
  display_name: '~',
  executing: false,
  id: '7e3556d7',
  job_name: '',
  label: '',
  last_used: 1544221519852.000,
  launch_parameters: {
    cluster: 'Local',
    container_image: '',
    name: 'R Session',
    placement_constraints: [
    ],
    queues: [
    ],
    resource_limits: [
    ],
    default_image: '',
    container_images: []
  },
  project_id: 'none',
  r_version: '3.2.3',
  r_version_home: '/usr/lib/R',
  r_version_label: '',
  running: true,
  suspend_size: 0,
  url: 'http://localhost:8787/s/d5de8cfc78a317e3556d7/',
  workbench: RStudio,
  working_dir: '~',
  pending: false,
  jobs: [],
  job_status: '',
  job_id: '',
  job_start_time: '',
  formatted: new Map<string & keyof ISession, Primitive>()
};

const exampleModel: IModel = {
  remaining_sessions: 1,
  shared_projects: [],
  projects: [],
  notebooks: [],
  recently_published: [],
  published_apps: [],
  published_reports: [],
  build: 'unknown',
  commit: 'bf215885f756fec3b89e583c22ee1c8ca259d1b8',
  copyright_year: 2019,
  debug_build: true,
  empty_project_id: 'cfc78a31',
  jobs: [ job1, job2 ],
  jobs_error: null,
  launcher_sessions: true,
  new_project_url: 'http://localhost:8787/s/d5de8cfc78a317e3556d7/?action=new_project',
  new_session_url: 'http://localhost:8787/s/57ea13c286bd33c286bd3/workspaces/new_session',
  open_project_url: 'http://localhost:8787/s/d5de8cfc78a317e3556d7/?action=open_project',
  release_name: 'Martha Washington',
  sessions: [ session1 ],
  systemUsername: 'jmcphers',
  timestamp: 1544221527642.000,
  username: 'jmcphers',
  userDisplayName: null,
  version: '99.9.9',
  workspaces_project_id: '3c286bd3',
  has_sessions: true,
  has_projects: false,
  has_apps: false,
  has_reports: false,
  has_published: false,
  has_active_jobs: true,
  has_completed_jobs: false,
  active_jobs: [],
  completed_jobs: [],
  short_commit: '',
  workbenches: [],
  clear_vscode_db_on_logout: true,
  clear_positron_db_on_logout: true
};

test('transform models correctly', () => {
  const displayModel = new DisplayModel(JSON.parse(JSON.stringify(exampleModel)));

  // Job associated with session should be filtered out
  expect(displayModel.model.jobs.length).toBe(1);

  // Job1 is the current job for Session1, so should be associated
  const session = displayModel.model.sessions[0];
  expect(session.job_id).toBe(job1.id);
  expect(session.job_status).toBe(job1.status);

  // Session formatted data should be filled out
  expect((session.formatted.get('display_name') as string)).toBe('(Home)');

  // without control over locale, we can only check that the string length is greater than something
  expect((session.formatted.get('last_used') as string).length).toBeGreaterThan(1);
});

test('transforms session URL correctly according to criteria', () => {

  // in order to transform the session URL to include launcher=1 the following must be true:
  // - the model must have launcher_sessions = true
  // - the session workbench must be "RStudio"
  // - the session must have a URL
  const session2 = JSON.parse(JSON.stringify(session1));
  session2.workbench = `NOT ${RStudio}`;

  const session3 = JSON.parse(JSON.stringify(session1));
  session3.url = '';

  const session4 = JSON.parse(JSON.stringify(session1));
  session4.url = 'an invalid url that is non-blank';

  exampleModel.sessions.push(session2);
  exampleModel.sessions.push(session3);
  exampleModel.sessions.push(session4);
  exampleModel.launcher_sessions = true;

  // session4 has an invalid URL - constructor should NOT throw an error
  const displayModel = new DisplayModel(JSON.parse(JSON.stringify(exampleModel)));

  // session1 meets all criteria
  const session1Url = new URL(displayModel.model.sessions[0].url);
  expect(session1Url.searchParams.get('launcher')).toBe('1');

  // session2 has the wrong workbench
  const session2Url = new URL(displayModel.model.sessions[1].url);
  expect(session2Url.searchParams.get('launcher')).toBeNull();

  // session3 has no url
  expect(() => { new URL(displayModel.model.sessions[2].url); }).toThrowError();

  // we can check this way because a deep copy of the model an all of its sessions
  // is created for the constructor. If the displayModel modifies the url, it will
  // not affect the original session object utilized in the template
  expect(displayModel.model.sessions[3].url).toBe(session4.url);

  exampleModel.launcher_sessions = false;
  // this should NOT throw an error
  const displayModelNoLauncher = new DisplayModel(JSON.parse(JSON.stringify(exampleModel)));

  // session1 meets all criteria, but launcher_sessions is off
  const session1UrlNoLauncher = new URL(displayModelNoLauncher.model.sessions[0].url);
  expect(session1UrlNoLauncher.searchParams.get('launcher')).toBeNull();

});

test('session has empty (but initialized) jobs array, even when NO job binds to it', () => {

  // dirty conversion hack to let us delete the "jobs" array from the data.
  // This is how we receive the session object directly from the server
  const session = createSession() as JSONPrimitive;
  delete session.jobs;

  const model = createModel();

  // job will have a tag that points to a session's id
  // it is considered an rstudio session
  // the session is NOT in the model, however
  model.jobs.push(createJob(createSession()));

  model.sessions.push(session as ISession);

  const displayModel = new DisplayModel(model);  

  expect(displayModel.model.sessions[0].jobs).toEqual([]);

});

test('active and completed jobs are identified correctly', () => {
  const model = createModel();

  const createWorkbenchJob = (status: string, tags: string[] = [ 'rstudio-r-script', 'job-runtime-env:R' ]) => {
    const job = createJob();
    job.status = status;
    job.tags = tags;
    return job;
  };

  // One completed and two active jobs.
  model.jobs.push(createWorkbenchJob('Finished'));
  model.jobs.push(createWorkbenchJob('Running'));
  model.jobs.push(createWorkbenchJob('Running'));

  // Two malformed jobs we should ignore.
  model.jobs.push(createWorkbenchJob('Finished', []));
  model.jobs.push(createWorkbenchJob('Running', []));

  const displayModel = new DisplayModel(model);
  expect(displayModel.model.active_jobs.length).toEqual(2);
  expect(displayModel.model.completed_jobs.length).toEqual(1);
});
