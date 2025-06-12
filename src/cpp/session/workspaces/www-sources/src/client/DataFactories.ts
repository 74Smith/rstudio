/*
 * DataFactories.ts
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

import { LaunchSpec } from 'launcher/LauncherModel';
import { 
  IJob,
  IModel,
  IPublishRecord,
  IRecentNotebook,
  IRecentProject,
  ISession, ISharedProject, Primitive
} from './Interface';
import { RStudio } from './Workbenches';

export function randHex(size = 8): string {
  return new Array<number>(size).fill(0).map(() => Math.floor(Math.random() * 16).toString(16)).join('').toLowerCase();
}

export function parseSessionUrl(urlString: string): { scope: string, projectId: string, sessionId: string } {
  // url: `${url.protocol}://${url.host}/s/${SCOPE_PREFIX}${this.model.empty_project_id}${id}`,
  const result = {
    scope: '',
    projectId: '',
    sessionId: ''
  };

  try {
    urlString = urlString.replace(/\/+$/, '');
    const url = new URL(urlString);

    // last argument in pathname
    const pathArgument = url.pathname.split('/').at(-1);
    if (!pathArgument) { return result; }

    // these offsets are taken from the actual server code
    result.scope = pathArgument.slice(0, 5);
    result.projectId = pathArgument.slice(5, 5 + 8);
    result.sessionId = pathArgument.slice(5 + 8);
  } catch (e) {
    console.error(e);
    /* do nothing */
  }

  return result;
}

const LOCAL_URL = 'http://localhost';
const USER = 'k8s';
const PATH = `/home/${USER}`;

export function createLaunchSpec(): LaunchSpec {
  return {
    cluster: 'Local',
    container_image: 'test-image',
    default_image: 'test-image',
    container_images: [ 'test-image', 'test-image-two' ],
    placement_constraints: [],
    queues: [],
    name: 'Local',
    resource_limits: []
  };
}

export function createSession(model?: IModel): ISession {
  const date = new Date();
  const now = date.valueOf();

  const session = {
    display_name: `${RStudio} Session`,
    id: randHex(8),
    url: LOCAL_URL,
    job_name: '',
    label: `${RStudio} Session`,
    running: false,
    executing: false,
    suspend_size: 0,
    r_version: '4.1.2',
    r_version_label: '',
    r_version_home: '/opt/R/4.1.2/lib/R',
    project_id: 'none',
    working_dir: PATH,
    created: now,
    last_used: now,
    workbench: RStudio,
    pending: false,
    job_status: '',
    job_id: '',
    job_start_time: '',
    activity_state: 'launching',
    last_state_updated: now,
    launch_parameters: createLaunchSpec(),
    jobs: [],
    formatted: new Map<string & keyof ISession, Primitive>()
  };
  
  if (model) {
    session.project_id = model.empty_project_id;
  }

  return session;
}

export function createRecentProject(model?: IModel): IRecentProject {
  const id = model ? model.empty_project_id : randHex();
  return {
    name: 'New Project',
    path: PATH,
    display_name: '',
    id,
    original_id: id,
    is_shared: false,
    last_used: Date.now(),
    last_used_today: false,
    owner: 'k8s',
    url: LOCAL_URL,
    canonical_path: PATH,
    formatted: new Map<string & keyof IRecentProject, Primitive>(),
    workbenches: [ 'RStudio' ],
    created: Date.now(),
    workspace: null,
    last_editor: 'RStudio',
    editors: ['RStudio'],
    last_r_version: null,
    last_python_version: null,
    launch_parameters: null
  };
}

export function createRecentNotebook(): IRecentNotebook {
  return {
    name: 'New Notebook',
    path: '/home/k8s/',
    last_used: Date.now()
  };
}

export function createSharedProject(): ISharedProject {
  return {
    shared_at: Date.now(),
    project_dir: PATH,
    project_id: randHex(),
    original_project_id: randHex(),
    shared_with: [],
    share_times: [],
    project_owner: USER,
    url: LOCAL_URL,
    canonical_path: PATH,
    created: null,
    last_r_version: null
  };
}

export function createPublishRecord(): IPublishRecord {
  return {
    appPath: PATH,
    edit_url: LOCAL_URL,
    name: 'New App',
    url: LOCAL_URL,
    formatted: new Map<string & keyof IPublishRecord, Primitive>()
  };
}

export function createJob(session?: ISession): IJob {
  const date = new Date();
  const id = randHex(16);
  let name = `${RStudio} Session`;
  const tags = [
    id,
    id.slice(0, 12),
    'rstudio-r-session',
    `rstudio-r-session-name:${RStudio} Session`
  ];
  if (session) {
    const url = new URL(session.url);
    const urlId = url.pathname.split('/').at(-1);
    tags[0] = Buffer.from(`${session.launch_parameters.cluster}:session-${urlId}-${USER}---rstudio-session-mpcnh`, 'utf8').toString('base64');
    tags[1] = tags[0].slice(0, 12);
    tags.push(session.id);
    tags.push(`rstudio-r-session-id:${session.id}`);
    name = `Session ${urlId} (${USER}) - ${RStudio} Session`;
  }
  return {
    args: [],
    command: '',
    cluster: session?.launch_parameters.cluster || 'Local',
    environment: [],
    exe: '',
    host: '',
    id,
    lastUpdateTime: date.toISOString(),
    name,
    queues: [],
    status: 'Running',
    stdin: '',
    submissionTime: date.toISOString(),
    tags,
    user: USER,
    workingDirectory: PATH,
    resourceLimits: session?.launch_parameters.resource_limits.slice() || [],
    placementConstraints: session?.launch_parameters.placement_constraints.slice() || [],
    formatted: new Map<string & keyof IJob, Primitive>()
  };
}

export function createModel(): IModel {
  const date = new Date();
  const now = date.valueOf();
  return {
    username: USER,
    systemUsername: USER,
    userDisplayName: null,
    sessions: [],
    remaining_sessions: 65535,
    shared_projects: [],
    projects: [],
    notebooks: [],
    recently_published: [],
    published_apps: [],
    published_reports: [],
    jobs: [],
    jobs_error: null,
    launcher_sessions: true,
    commit: '99999999999999999999999999999999',
    version: `${date.getFullYear()}.${(date.getMonth() + 1).toString().padStart(2, '0')}.999-dev+999.pro9`,
    release_name: 'Steel Sheet',
    copyright_year: date.getFullYear(),
    debug_build: true,
    build: '1',
    timestamp: now,
    empty_project_id: randHex(),
    workspaces_project_id: randHex(),
    new_project_url: `${LOCAL_URL}/new_session?action=new_project`,
    new_session_url: `${LOCAL_URL}/new_session`,
    open_project_url: `${LOCAL_URL}/new_session?action=open_project`,
    has_sessions: false,
    has_projects: false,
    has_apps: false,
    has_reports: false,
    has_published: false,
    has_active_jobs: false,
    has_completed_jobs: false,
    active_jobs: [],
    completed_jobs: [],
    short_commit: '99999999',
    workbenches: [ RStudio ],
    clear_vscode_db_on_logout: true,
    clear_positron_db_on_logout: true
  };
}
