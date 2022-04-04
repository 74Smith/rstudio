import { IJob, ISession, Primitive } from './Interface';
import { sessionStatus } from './Status';

const now = new Date().getTime();
const R_WORKBENCH = 'RStudio';
const NON_R_WORKBENCH = 'Anything Else';

// this default session is not running and not executing
const defaultSession: ISession = {
  created: now,
  display_name: '~',
  executing: false,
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


test('Session in "Pending" state', () => {

  const session: ISession = {
    ...defaultSession,
    job_status: 'Pending'
  };
  
  expect(sessionStatus(session).name).toBe('Pending');
  expect(sessionStatus(session).promptRequired).toBe(true);

  // test that pending jobs also influence the status
  // note that the job_status is NOT "Pending"
  const sessionWithJobs: ISession = {
    ...defaultSession,
    job_status: 'Standby',
    jobs: [ { ...defaultJob, status: 'Pending' } ]
  };

  expect(sessionStatus(sessionWithJobs).name).toBe('Pending');
  expect(sessionStatus(sessionWithJobs).promptRequired).toBe(true);

});


test('Session in "Preparing" state', () => {

  // executing is false
  // running is false
  const session: ISession = {
    ...defaultSession,
    job_status: 'Running',
    running: false
  };

  expect(sessionStatus(session).name).toBe('Preparing');
  expect(sessionStatus(session).promptRequired).toBe(true);

});

test('Session in "Suspended" or "Halted" state', () => {

  // executing is false
  // running is false
  // workbench must be RStudio
  const rSession: ISession = {
    ...defaultSession,
    job_status: 'Anything Else',
    workbench: R_WORKBENCH
  };

  // do not pass suspending flag
  expect(sessionStatus(rSession).name).toBe('Suspended');
  expect(sessionStatus(rSession).promptRequired).toBe(true);

  // executing is false
  // running is false
  // workbench is something else
  const otherSession: ISession = {
    ...defaultSession,
    job_status: 'Anything Else',
    workbench: NON_R_WORKBENCH
  };

  // do not pass suspending flag
  expect(sessionStatus(otherSession).name).toBe('Halted');
  expect(sessionStatus(otherSession).promptRequired).toBe(true);

});


test('Session in "Killed" state', () => {

  // executing is false
  // job is running but not the session
  const session: ISession = {
    ...defaultSession,
    running: true,
    job_status: 'Anything Else'
  };

  // launcher must be true
  // session has no jobs so it should report 'Killed' and ignore the job_status
  expect(sessionStatus(session, true).name).toBe('Killed');

  // session is not an RStudio workbench
  // session has jobs
  // job_status is something other than "Finished"
  // the status value in the job is ignored
  session.jobs = [ { ...defaultJob, status: 'Finished' } ];
  expect(sessionStatus(session, true).name).toBe('Active');
  expect(sessionStatus(session, true).promptRequired).toBe(false);

  session.job_status = 'Finished';
  expect(sessionStatus(session, true).name).toBe('Killed');
  expect(sessionStatus(session, true).promptRequired).toBe(true);

});


test('Session in "Suspending" state', () => {

  // must be RStudio workbench
  const session: ISession = {
    ...defaultSession,
    running: true,
    job_status: 'Anything Else',
    workbench: R_WORKBENCH,
    jobs: [ { ...defaultJob, status: 'Finished' } ]
  };

  // only applies to running sessions
  expect(sessionStatus(session, true).name).toBe('Suspending');
  expect(sessionStatus(session, true).promptRequired).toBe(true);

  session.running = false;
  expect(sessionStatus(session, true).name).toBe('Suspended');
  expect(sessionStatus(session, true).promptRequired).toBe(true);

  // does not apply to non RStudio workbenches
  session.running = true;
  session.workbench = NON_R_WORKBENCH;
  expect(sessionStatus(session, true).name).toBe('Active');
  expect(sessionStatus(session, true).promptRequired).toBe(false);

});


test('Session in "Executing" state', () => {

  // executing is true
  // only applies to RStudio
  const session: ISession = {
    ...defaultSession,
    running: true,
    executing: true,
    job_status: 'Running',
    workbench: R_WORKBENCH
  };

  expect(sessionStatus(session).name).toBe('Executing');
  expect(sessionStatus(session).promptRequired).toBe(false);

});


test('Session in "Idle" state', () => {

  // executing is false
  // only applies to RStudio
  const session: ISession = {
    ...defaultSession,
    running: true,
    job_status: 'Running',
    workbench: R_WORKBENCH
  };

  expect(sessionStatus(session).name).toBe('Idle');

});


test('Session in "Active" state', () => {

  // executing is false
  // applies to any other type of workbench
  const session: ISession = {
    ...defaultSession,
    running: true,
    job_status: 'Running',
    workbench: NON_R_WORKBENCH
  };

  expect(sessionStatus(session).name).toBe('Active');
  expect(sessionStatus(session).promptRequired).toBe(false);

  // also test an unhappy path - logic should handle this case
  // by ignoring the "executing" flag. It only applies to RStudio workbenches
  session.executing = false;

  expect(sessionStatus(session).name).toBe('Active');
  expect(sessionStatus(session).promptRequired).toBe(false);

});
