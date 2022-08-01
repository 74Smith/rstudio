/*
 * Status.test.ts
 *
 * Copyright (C) 2022 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { IJob, ISession, Primitive } from './Interface';
import { sessionStatus } from './Status';
import { RStudioPro } from './Workbenches';

const now = new Date().getTime();
const R_WORKBENCH = RStudioPro;
const NON_R_WORKBENCH = 'Anything Else';

// this default session is not running and not executing
const defaultSession: ISession = {
  created: now,
  display_name: '~',
  executing: false,
  activity_state: '',
  last_state_updated: 0,
  id: '12345678',
  job_name: '',
  label: '',
  last_used: now,
  launch_parameters: {
    cluster: '',
    container_image: '',
    name: 'R Session',
    placement_constraints: [],
    queues: [],
    resource_limits: [],
    default_image: '',
    container_images: []
  },
  project_id: 'none',
  r_version: '4.1.3',
  r_version_home: '/usr/lib/R',
  r_version_label: '',
  running: false,
  suspend_size: 1000,
  url: 'http://localhost:8787/',
  workbench: NON_R_WORKBENCH,
  working_dir: '~',
  pending: false,
  jobs: [],
  job_status: '',
  job_id: '',
  job_start_time: '',
  formatted: new Map<string & keyof ISession, Primitive>()
};

// the default job is finished
const defaultJob: IJob = {
  id: '',
  pid: 0,
  cluster: '',
  name: '',
  user: 'temp1',
  queues: [],
  workingDirectory: '',
  host: '',
  status: 'Finished',
  command: '',
  exe: '',
  args: [],
  stdin: '',
  environment: [],
  placementConstraints: [],
  lastUpdateTime: new Date().toLocaleString('en-us'),
  submissionTime: new Date().toISOString(),
  resourceLimits: [],
  tags: [],
  formatted: new Map<string & keyof IJob, Primitive>()
};

test('Session displays pending status description correctly', () => {

  // must be RStudio Pro workbench
  // this isn't really a possible state, but it should still display properly
  // with two pending jobs in the description
  const session: ISession = {
    ...defaultSession,
    activity_state: 'pending',
    workbench: R_WORKBENCH,
    suspend_size: 10_000,
    jobs: [ 
      { ...defaultJob, status: 'Pending' },
      { ...defaultJob, status: 'Pending' } 
    ]
  };

  const { name, description, interactionEnabled } = sessionStatus(session);
  // only applies to running sessions
  expect(name).toBe('pending');
  expect(description.endsWith('2 processes are in a pending state.')).toBe(true);
  expect(interactionEnabled).toBe(true);

});
