/*
 * Interface.ts
 *
 * Copyright (C) 2018 by RStudio, Inc.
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
   display_name_formatted: string;
   id: string;
   url: string;
   launch_url: string;
   quit_url: string;
   label: string;
   running: boolean;
   executing: boolean;
   suspend_size: number;
   suspend_size_formatted: number;
   idle: boolean;
   job_status: string;
   pending: boolean;
   r_version: string;
   r_version_label: string;
   r_version_home: string;
   project_id: string;
   job_id: string;
   job_start_time: string;
   launch_parameters: LaunchSpec;
   working_dir: string;
   working_dir_formatted: string;
   created: number;
   created_formatted: string;
   last_used: number;
   last_used_formatted: string;
   jobs: IJob[];
}

interface INewSessionRequest {
   project_id: string;
   working_directory: string;
   launch_parameters: LaunchSpec | null
}

interface INewSession {
   url: string;
   id: string;
   when: number;
}

interface IRecentProject {
   name: string;
   path: string;
   path_formatted: string;
   id: string;
   is_shared: boolean;
   last_used: number;
   last_used_today: boolean;
   last_used_formatted: string;
   owner: string;
   url: string;
   canonical_path: string;
}

interface IShareTime {
   user: string;
   time: number;
}

interface ISharedProject {
   shared_at: number;
   project_dir: string;
   project_id: string;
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
   exitCode: number;
   host: string;
   id: string;
   lastUpdateTime: string;
   name: string;
   pid: number;
   queues: string[];
   status: string;
   statusMessage: string;
   stdin: string;
   submissionTime: string;
   tags: string[];
   user: string;
   workingDirectory: string;
   container: IContainer;
   resourceLimits: ResourceLimit[];
   placementConstraints: PlacementConstraint[];
}

interface IJobStatusUpdate {
   jobId: string;
   status: string;
}

interface ISessionJobResult {
   jobs: IJob[];
}

interface IModel {
   username: string;
   sessions: ISession[];
   shared_projects: ISharedProject[];
   projects: IRecentProject[];
   has_sessions: boolean;
   has_projects: boolean;
   has_apps: boolean;
   has_reports: boolean;
   has_published: boolean;
   has_active_jobs: boolean;
   has_completed_jobs: boolean;
   recently_published: IPublishRecord[];
   published_apps: IPublishRecord[];
   published_reports: IPublishRecord[];
   jobs: IJob[];
   active_jobs: IJob[];
   completed_jobs: IJob[];
   jobs_error: string;
   launcher_sessions: boolean;
   commit: string;
   short_commit: string;
   version: string;
   build: string;
   timestamp: number;
   empty_project_id: string;
   workspaces_project_id: string;
   new_project_url: string;
   open_project_url: string;
}

