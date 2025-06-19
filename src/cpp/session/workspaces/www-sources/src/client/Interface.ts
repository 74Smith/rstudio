/*
 * Interface.ts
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

import { LaunchSpec, PlacementConstraint, ResourceLimit } from 'launcher/LauncherModel';

/* eslint-disable @typescript-eslint/no-explicit-any */

// perform an interface merge with the existing Window interface
declare global {
  interface Window {
    JOB_WINDOW_HANDLE: Window | null;
  }
}

export type JSONPrimitive = Record<string, any>;

export type Indexable = {
  [key: string | number | symbol]: any;
};

export type Primitive = string | number | boolean | null | undefined | symbol | bigint;

export interface Formatted<Type> {
  formatted: Map<string & keyof Type, Primitive>;
}

export interface ISessionPrimitive extends Indexable {
  display_name: string;
  id: string;
  url: string;
  job_name: string;
  label: string;
  running: boolean;
  executing: boolean;
  suspend_size: number;
  r_version: string;
  r_version_label: string;
  r_version_home: string;
  project_id: string;
  working_dir: string;
  created: number;
  last_used: number;
  workbench: string;
  pending: boolean;
  job_status: string;
  job_id: string;
  job_start_time: string;
  activity_state: string;
  last_state_updated: number;
  status_detail?: string;
}

export interface ISession extends ISessionPrimitive, Formatted<ISession> {
  launch_parameters: LaunchSpec;
  jobs: IJob[];
}

export interface INewSessionRequest {
  project_id: string;
  working_directory: string;
  workbench: string;
  workspace: string | null;
  launch_parameters: LaunchSpec | null;
}

export interface INewSession {
  url: string;
  id: string;
  project_id: string;
  when: number;
  name: string;
  activity_state?: string;
  status_detail?: string;
}

export interface IRecentProject extends Formatted<IRecentProject> {
  name: string;
  path: string;
  display_name: string;
  id: string;
  original_id: string;
  is_shared: boolean;
  last_used: number;
  last_used_today: boolean;
  owner: string;
  url: string;
  canonical_path: string;
  workbenches: string[];
  not_found?: boolean;
  created: number | null;
  workspace: string | null;
  last_editor: string;
  editors: string[];
  last_r_version: string | null;
  last_python_version: string | null;
  launch_parameters: any | null;
}

export interface IRecentNotebook {
  name: string;
  path: string;
  last_used: number;
}

export interface IShareTime {
  user: string;
  time: number;
}

export interface ISharedProject {
  shared_at: number;
  created: number | null;
  project_dir: string;
  project_id: string;
  original_project_id: string;
  shared_with: string[];
  share_times: IShareTime[];
  project_owner: string;
  url: string;
  canonical_path: string;
  last_r_version: string | null;
}

export interface IPublishRecord extends Formatted<IPublishRecord> {
  appPath: string;
  edit_url: string;
  name: string;
  url: string;
  projectId?: string
}

export interface IEnvVar {
  name: string;
  value: string;
}

export interface IContainer {
  image: string;
}

export interface IJob extends Formatted<IJob> {
  args: string[];
  command: string;
  cluster: string;
  environment: IEnvVar[];
  exe: string;
  exitCode?: number;
  host: string;
  id: string;
  lastUpdateTime: string;
  name: string;
  pid?: number;
  queues: string[];
  status: string;
  statusMessage?: string;
  stdin: string;
  submissionTime: string;
  tags: string[];
  user: string;
  workingDirectory: string;
  container?: IContainer;
  resourceLimits: ResourceLimit[];
  placementConstraints: PlacementConstraint[];
  resourceProfile?: string;
  auditing_status?: string;
}

export interface IJobStatusUpdate {
  jobId: string;
  status: string;
  statusMessage?: string;
}

export interface IJobResourceUtilization {
  jobId: string;
  cpuPercent: number;
  cpuTime: number;
  residentMemory: number;
  virtualMemory: number;
}

export interface ISessionJobResult {
  session: ISession;
  jobs: IJob[];
}

export interface IJobResult {
  job: IJob;
}

export interface IAuditedJobResult {
  audited_job: IJob;
}

export interface IAuditedJobsResult {
  error?: IError;
  result: boolean;
  audited_jobs?: IJob[];
}

export interface IJobOutput {
  output: string;
  outputType: string;
  jobId: string;
}

export interface IError {
  code: number;
  message: string;
  location?: string;
  error?: IError;
}

export interface IRpcError {
  error: IError;
}

export interface IAwsRolesResult {
  error?: IError;
  result: boolean;
  role_arns?: string[];
  role_session_name?: string;
}

export interface IDatabricksInstance {
   name: string;
   display_name?: string;
   url: string;
   auth_url: string;
   token_url: string;
   authenticated: boolean;
   client_id?: string;
   scopes?: string[];
}

export interface IDatabricksInstancesResult {
  error?: IError;
  result: boolean;
  instances?: IDatabricksInstance[];
}

export interface ISnowflakeAccount {
  account_id: string;
  client_id: string;
  issuer: string;
  auth_url: string;
  token_url: string;
  display_name?: string;
}

export interface ISnowflakeAccountsResult {
  error?: IError;
  result: boolean;
  accounts?: ISnowflakeAccount[];
}

export interface ISnowflakeRole {
   account_id: string;
   authenticated: boolean;
   name: string;
}

export interface ISnowflakeRolesResult {
  error?: IError;
  result: boolean;
  roles?: ISnowflakeRole[];
  refresh_allowed?: boolean;
}

export interface ISnowflakeRefreshRolesResult {
  error?: IError;
  message?: string;
  result: boolean;
  roles?: ISnowflakeRole[];
}

export interface IModel {
  username: string;
  systemUsername: string;
  userDisplayName: string | null;
  sessions: ISession[];
  remaining_sessions: number;
  shared_projects: ISharedProject[];
  projects: IRecentProject[];
  notebooks: IRecentNotebook[];
  recently_published: IPublishRecord[];
  published_apps: IPublishRecord[];
  published_reports: IPublishRecord[];
  jobs: IJob[];
  jobs_error: IRpcError | null;
  launcher_sessions: boolean;
  commit: string;
  version: string;
  release_name: string;
  copyright_year: number;
  debug_build: boolean;
  build: string;
  timestamp: number;
  empty_project_id: string;
  workspaces_project_id: string;
  new_project_url: string;
  new_session_url: string;
  open_project_url: string;
  has_sessions: boolean;
  has_projects: boolean;
  has_apps: boolean;
  has_reports: boolean;
  has_published: boolean;
  has_active_jobs: boolean;
  has_completed_jobs: boolean;
  active_jobs: IJob[];
  completed_jobs: IJob[];
  short_commit: string;
  workbenches: string[];
  clear_vscode_db_on_logout: boolean;
  clear_positron_db_on_logout: boolean;
  workbench_session_timeout_kill_hours?: Record<string, number>;
  error?: string;
}

interface IErrorProperties {
  [propertyName: string]: string
}

export interface ILaunchError {
  code: string
  message: string
  error: ILaunchError
  properties: IErrorProperties
}

export interface IPackage {
  name: string;
  version: string;
}

export interface IOutputSignature {
  signature: string;
  algorithm: string
  verified: boolean
  public_key_id: string
  verification_error: string
}

export interface IAuditDetails {
  script_output: {
    signing?: IOutputSignature;
    user_defined_data: IUserDefinedData[];
  };
  environment?: {
    summary: {
      python_environment: {
        version: string;
        packages: IPackage[] | null;
      };
      r_environment: {
        version: string;
        packages: IPackage[] | null; 
        blas_lib: string | null;
        lapack_lib: string | null;
        lib_paths: string[] | null;
      };
      env: IEnvVar[]; 
      kernel: {
        release: string;
        version: string;
        architecture: string;
      };
      os: {
        name: string;
        vendor: string;
        version: string;
        release: string;
      };
      locale: string; // Locale information as a string
    };
  };
}

export interface IUserDefinedData {
  file_name: string;
  file_contents: string; // Base64-encoded file contents
}

export interface IAuditDetailsResult {
  audit_details: IAuditDetails;
}
