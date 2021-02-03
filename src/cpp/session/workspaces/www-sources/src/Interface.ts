/*
 * Interface.ts
 *
 * Copyright (C) 2021 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

/* tslint:disable:no-reference */
/// <reference path="../../../../server/launcher/www-launcher/js/launcher.d.ts" />

interface ISession {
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
   launch_parameters: LaunchSpec;
   working_dir: string;
   created: number;
   last_used: number;
   workbench: string;
}

interface ISessionFormatted extends ISession {
   working_dir_formatted: string;
   display_name_formatted: string;
   suspend_size_formatted: number;
   last_used_formatted: string;
   created_formatted: string;
   pending: boolean;
   jobs: IJob[];
   job_status: string;
   job_id: string;
   job_start_time: string;
}

interface INewSessionRequest {
   project_id: string;
   working_directory: string;
   workbench: string;
   launch_parameters: LaunchSpec | null
}

interface INewSession {
   url: string;
   id: string;
   project_id: string;
   when: number;
}

interface IRecentProject {
   name: string;
   path: string;
   path_formatted: string;
   id: string;
   original_id: string;
   is_shared: boolean;
   last_used: number;
   last_used_today: boolean;
   last_used_formatted: string;
   owner: string;
   url: string;
   canonical_path: string;
}

interface IRecentNotebook {
   name: string;
   path: string;
   last_used: number;
}

interface IShareTime {
   user: string;
   time: number;
}

interface ISharedProject {
   shared_at: number;
   project_dir: string;
   project_id: string;
   original_project_id: string;
   shared_with: string[];
   share_times: IShareTime[];
   project_owner: string;
   url: string;
   canonical_path: string;
}

interface IPublishRecord {
   appPath: string;
   edit_url: string;
   name: string;
   path_formatted: string;
   url: string;
   when: string;
   when_formatted: string;
}

interface IEnvVar {
   name: string;
   value: string;
}

interface IContainer {
   image: string;
}

interface IJob {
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
   submission_formatted: string;
   tags: string[];
   user: string;
   workingDirectory: string;
   container?: IContainer;
   resourceLimits: ResourceLimit[];
   placementConstraints: PlacementConstraint[];
}

interface IJobStatusUpdate {
   jobId: string;
   status: string;
   statusMessage?: string;
}

interface IJobResourceUtilization {
   jobId: string;
   cpuPercent: number;
   cpuTime: number;
   residentMemory: number;
   virtualMemory: number;
}

interface ISessionJobResult {
   jobs: IJob[];
}

interface IJobResult {
   job: IJob;
}

interface IJobOutput {
   output: string;
   outputType: string;
   jobId: string;
}

interface IError {
   code: number;
   message: string;
   location?: string;
   error?: IError;
}

interface IRpcError {
   error: IError; 
}

interface IModel {
   username: string;
   systemUsername: string;
   sessions: ISession[];
   remaining_sessions: number;
   shared_projects: ISharedProject[];
   projects: IRecentProject[];
   notebooks: IRecentNotebook[];
   recently_published: IPublishRecord[];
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
}

interface IModelFormatted extends IModel {
   sessions: ISessionFormatted[];
   remaining_sessions: number;
   published_apps: IPublishRecord[];
   published_reports: IPublishRecord[];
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
}

