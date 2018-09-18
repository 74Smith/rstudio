/*
 * model.ts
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

interface Session {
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
   created: number;
   last_used: number;
}

interface NewSessionRequest {
   project_id: string;
   working_directory: string;
   launch_parameters: LaunchSpec
}

interface NewSession {
   url: string;
   id: string;
   when: number;
}

interface RecentProject {
   name: string;
   path: string;
   id: string;
   is_shared: boolean;
   last_used: number;
   owner: string;
   url: string;
   canonical_path: string;
}

interface ShareTime {
   user: string;
   time: number;
}

interface SharedProject {
   shared_at: number;
   project_dir: string;
   project_id: string;
   shared_with: string[];
   share_times: ShareTime[];
   project_owner: string;
   url: string;
   canonical_path: string;
}

interface PublishRecord {
   appPath: string;
}

interface EnvVar {
   name: string;
   value: string;
}

interface Container {
   image: string;
}

interface Job {
   args: string[];
   command: string;
   environment: EnvVar[];
   exe: string;
   exitCode: number;
   host: string;
   id: string;
   lastUpdateTime: string;
   name: string;
   pid: number;
   status: string;
   stdin: string;
   submissionTime: string;
   tags: string[];
   user: string;
   workingDirectory: string;
   container: Container;
   resourceLimits: ResourceLimit[];
}

interface JobStatusUpdate {
   jobId: string;
   status: string;
}

interface Model {
   username: string;
   sessions: Session[];
   shared_projects: SharedProject[];
   projects: RecentProject[];
   has_sessions: boolean;
   has_projects: boolean;
   has_apps: boolean;
   has_reports: boolean;
   has_published: boolean;
   has_active_jobs: boolean;
   has_completed_jobs: boolean;
   recently_published: PublishRecord[];
   published_apps: PublishRecord[];
   published_reports: PublishRecord[];
   jobs: Job[];
   active_jobs: Job[];
   completed_jobs: Job[];
   jobs_error: string;
   launcher_sessions: boolean;
   commit: string;
   short_commit: string;
   version: string;
   build: string;
   timestamp: number;
   empty_project_id: string;
   workspaces_project_id: string;
}

