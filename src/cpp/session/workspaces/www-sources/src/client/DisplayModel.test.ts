/*
 * DisplayModel.test.ts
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

import {
   IJob,
   IModel,
   ISession,
   Primitive
} from "./Interface";
import DisplayModel from "./DisplayModel"

const job1: IJob = {
   "args" : [],
   "cluster" : "Local",
   "command" : "",
   "environment" : [],
   "exe" : "",
   "host" : "",
   "id" : "TG9jYWw6bHJZZTdkM0V3U1RYNVlLZUt4T0dxUT09",
   "lastUpdateTime" : "2018-12-07T22:25:17.599318Z",
   "name" : "Session d5de8cfc78a317e3556d7 (jmcphers) - R Session",
   "placementConstraints" : [],
   "queues" : [],
   "resourceLimits" : [],
   "status" : "Running",
   "stdin" : "",
   "submissionTime" : "2018-12-07T22:25:17.495590Z",
   "tags" : [
      "d5de8cfc78a317e3556d7",
      "d5de8cfc78a31",
      "7e3556d7",
      "rstudio-r-session",
      "rstudio-r-session-name:R Session",
      "rstudio-r-session-id:d5de8cfc78a317e3556d7"
   ],
   "user" : "",
   "workingDirectory" : "",
   formatted: new Map<string & keyof IJob, Primitive>()
};
job1.formatted.set("submissionTime", "1:30 PM")

const job2: IJob = {
   "args" : [],
   "cluster" : "Local",
   "command" : "",
   "environment" : [],
   "exe" : "",
   "host" : "",
   "id" : "TG9jYWw6ckpYTGVOOTUyNzZhUk5LcFg3UFJHdz09",
   "lastUpdateTime" : "2018-12-07T17:41:42.887701Z",
   "name" : "Session d5de8cfc78a31461fe64b (jmcphers) - ~",
   "placementConstraints" : [],
   "queues" : [],
   "resourceLimits" : [],
   "status" : "Finished",
   "stdin" : "",
   "submissionTime" : "2018-12-07T17:41:42.781464Z",
   "tags" : [
      "d5de8cfc78a31461fe64b",
      "d5de8cfc78a31",
      "461fe64b",
      "rstudio-r-session",
      "rstudio-r-session-name:~",
      "rstudio-r-session-id:d5de8cfc78a31461fe64b"
   ],
   "user" : "",
   "workingDirectory" : "",
   formatted: new Map<string & keyof IJob, Primitive>()
};
job2.formatted.set("submissionTime", "1:30 PM")

const session1: ISession = {
   "created" : 1544221517472.000,
   "display_name" : "~",
   "executing" : false,
   "id" : "7e3556d7",
   "job_name": "",
   "label" : "",
   "last_used" : 1544221519852.000,
   "launch_parameters" : {
      "cluster" : "Local",
      "container_image" : "",
      "name" : "R Session",
      "placement_constraints" : [
      ],
      "queues" : [
      ],
      "resource_limits" : [
      ]
   },
   "project_id" : "none",
   "r_version" : "3.2.3",
   "r_version_home" : "/usr/lib/R",
   "r_version_label" : "",
   "running" : true,
   "suspend_size" : 0,
   "url" : "http://localhost:8787/s/d5de8cfc78a317e3556d7/",
   "workbench": "RStudio",
   "working_dir" : "~",
   pending: false,
   jobs: [],
   job_status: "",
   job_id: "",
   job_start_time: "",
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
   "build" : "unknown",
   "commit" : "bf215885f756fec3b89e583c22ee1c8ca259d1b8",
   "copyright_year" : 2019,
   "debug_build" : true,
   "empty_project_id" : "cfc78a31",
   "jobs" : [ job1, job2 ],
   "jobs_error" : null,
   "launcher_sessions" : true,
   "new_project_url" : "http://localhost:8787/s/d5de8cfc78a317e3556d7/?action=new_project",
   "new_session_url" : "http://localhost:8787/s/57ea13c286bd33c286bd3/workspaces/new_session",
   "open_project_url" : "http://localhost:8787/s/d5de8cfc78a317e3556d7/?action=open_project",
   "release_name" : "Martha Washington",
   "sessions" : [ session1 ],
   "systemUsername": "jmcphers",
   "timestamp" : 1544221527642.000,
   "username" : "jmcphers",
   "version" : "99.9.9",
   "workspaces_project_id" : "3c286bd3",
   has_sessions: true,
   has_projects: false,
   has_apps: false,
   has_reports: false,
   has_published: false,
   has_active_jobs: true,
   has_completed_jobs: false,
   active_jobs: [],
   completed_jobs: [],
   short_commit: "",
   workbenches: []
};

it('transforms models correctly', () => {
   const model = new DisplayModel(exampleModel);

   // Job associated with session should be filtered out
   expect(model.model.jobs.length).toBe(1);

   // Job1 is the current job for Session1, so should be associated
   const session = model.model.sessions[0];
   expect(session.job_id).toBe(job1.id);
   expect(session.job_status).toBe(job1.status);

   // Session formatted data should be filled out
   expect((session.formatted.get("display_name") as string).length).toBeGreaterThan(0);
   expect((session.formatted.get("last_used") as string).length).toBeGreaterThan(0);
});


