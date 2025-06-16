/*
 * types.ts
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

import type { ZodRecentProject } from "./schemas"
import type { LaunchSpec, PlacementConstraint, ResourceLimit } from "@/lib/api/launcher_types"

/* eslint-disable @typescript-eslint/no-explicit-any */

// perform an interface merge with the existing Window interface
declare global {
  interface Window {
    JOB_WINDOW_HANDLE: Window | null
  }
}

export type JSONPrimitive = Record<string, any>

export interface Session {
  display_name: string
  id: string
  url: string
  job_name: string
  label: string
  running: boolean
  executing: boolean
  suspend_size: number
  r_version: string
  r_version_label: string
  r_version_home: string
  project_id: string
  working_dir: string
  created: number
  last_used: number
  workbench: string
  pending: boolean
  job_status: string
  job_id: string
  job_start_time: string
  activity_state: string
  last_state_updated: number
  status_detail?: string
  launch_parameters: LaunchSpec
  jobs: Job[]
}

export interface NewSessionRequest {
  project_id: string
  working_directory: string
  workbench: string
  launch_parameters: LaunchSpec | null
}

export interface NewSessionResult {
  url: string
  id: string
  project_id: string
  when: number
  name: string
  activity_state?: string
  status_detail?: string
}

export interface RecentNotebook {
  name: string
  path: string
  last_used: number
}

export interface ShareTime {
  user: string
  time: number
}

export interface SharedProject {
  shared_at: number
  project_dir: string
  project_id: string
  original_project_id: string
  shared_with: string[]
  share_times: ShareTime[]
  project_owner: string
  url: string
  canonical_path: string
}

export interface PublishRecord {
  appPath: string
  edit_url: string
  name: string
  url: string
  projectId?: string
}

export interface EnvVar {
  name: string
  value: string
}

export interface Container {
  image: string
}

export interface Job {
  args: string[]
  command: string
  cluster: string
  environment: EnvVar[]
  exe: string
  exitCode?: number
  host: string
  id: string
  lastUpdateTime: string
  name: string
  pid?: number
  queues: string[]
  status: string
  statusMessage?: string
  stdin: string
  submissionTime: string
  tags: string[]
  user: string
  workingDirectory: string
  container?: Container
  resourceLimits: ResourceLimit[]
  placementConstraints: PlacementConstraint[]
  resourceProfile?: string
  auditing_status?: string
}

export interface JobInfo extends Job {
  stdoutFile: string
  stderrFile: string
  exposedPorts: string[]
  mounts: string[]
  config: string[]
  metadata: Record<string, string>
  instanceId: string
}

export interface JobStatusUpdate {
  jobId: string
  status: string
  statusMessage?: string
}

export interface JobResourceUtilization {
  jobId: string
  cpuPercent: number
  cpuTime: number
  residentMemory: number
  virtualMemory: number
}

export interface SessionJobResult {
  session: Session
  jobs: Job[]
}

export interface GetJobResult {
  job: JobInfo
  result: boolean
}

export interface GetJobsResult {
  jobs: JobInfo[]
  result: boolean
}

export interface AuditedJobResult {
  audited_job: Job
}

export interface AuditedJobsResult {
  error?: ApiError
  result: boolean
  audited_jobs?: Job[]
}

export interface JobOutput {
  output: string
  outputType: string
  jobId: string
}

export interface ApiError {
  code: number
  message: string
  location?: string
  error?: ApiError
}

export interface RpcError {
  error: ApiError
}

export interface AwsRolesResult {
  error?: ApiError
  result: boolean
  role_arns?: string[]
  role_session_name?: string
}

export interface DatabricksInstance {
  name: string
  display_name?: string
  url: string
  auth_url: string
  token_url: string
  authenticated: boolean
  client_id?: string
  scopes?: string[]
}

export interface DatabricksInstancesResult {
  error?: ApiError
  result: boolean
  instances?: DatabricksInstance[]
}

export interface SnowflakeAccount {
  account_id: string
  client_id: string
  issuer: string
  auth_url: string
  token_url: string
  display_name?: string
}

export interface SnowflakeAccountsResult {
  error?: ApiError
  result: boolean
  accounts?: SnowflakeAccount[]
}

export interface SnowflakeRole {
  account_id: string
  authenticated: boolean
  name: string
}

export interface AddAppRoleRequest {
  app_name: string
  instance_id: string
  role_name: string
}

export interface SnowflakeRolesResult {
  error?: ApiError
  result: boolean
  roles?: SnowflakeRole[]
  refresh_allowed?: boolean
}

export interface SnowflakeRefreshRolesResult {
  error?: ApiError
  message?: string
  result: boolean
  roles?: SnowflakeRole[]
}

export interface Model {
  username: string
  systemUsername: string
  userDisplayName: string | null
  sessions: Session[]
  remaining_sessions: number
  shared_projects: SharedProject[]
  projects: ZodRecentProject[]
  notebooks: RecentNotebook[]
  recently_published: PublishRecord[]
  published_apps: PublishRecord[]
  published_reports: PublishRecord[]
  jobs: Job[]
  jobs_error: RpcError | null
  launcher_sessions: boolean
  commit: string
  version: string
  release_name: string
  copyright_year: string
  debug_build: boolean
  build: string
  timestamp: number
  empty_project_id: string
  workspaces_project_id: string
  new_project_url: string
  new_session_url: string
  open_project_url: string
  has_sessions: boolean
  has_projects: boolean
  has_apps: boolean
  has_reports: boolean
  has_published: boolean
  has_active_jobs: boolean
  has_completed_jobs: boolean
  active_jobs: Job[]
  completed_jobs: Job[]
  short_commit: string
  workbenches: string[]
  clear_vscode_db_on_logout: boolean
  clear_positron_db_on_logout: boolean
  workbench_session_timeout_kill_hours?: Record<string, number>
  error?: string
}

export interface LaunchError {
  code: string
  message: string
  error: LaunchError
  properties: Record<string, string>
}

export interface Package {
  name: string
  version: string
}

export interface OutputSignature {
  signature: string
  algorithm: string
  verified: boolean
  public_key_id: string
  verification_error: string
}

export interface AuditDetails {
  script_output: {
    signing?: OutputSignature
    user_defined_data: UserDefinedData[]
  }
  environment?: {
    summary: {
      python_environment: {
        version: string
        packages: Package[] | null
      }
      r_environment: {
        version: string
        packages: Package[] | null
        blas_lib: string | null
        lapack_lib: string | null
        lib_paths: string[] | null
      }
      env: EnvVar[]
      kernel: {
        release: string
        version: string
        architecture: string
      }
      os: {
        name: string
        vendor: string
        version: string
        release: string
      }
      locale: string // Locale information as a string
    }
  }
}

export interface UserDefinedData {
  file_name: string
  file_contents: string // Base64-encoded file contents
}

export interface AuditDetailsResult {
  audit_details: AuditDetails
}

export interface SessionExpirationData {
  sessionId: string
  workbench?: string
  timeout?: number
  // no value means no expiration / do not calculate / skip monitoring
  expirationTime?: number
}

export interface GetLastSeenResponseTimeout {
  sessionId: string
  lastSeen: string
  username: string
}

export interface GetLastSeenResponse {
  success: boolean
  timeouts: GetLastSeenResponseTimeout[]
}
