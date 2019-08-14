/*
 * JobLauncherServerOperationsPro.java
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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
package org.rstudio.studio.client.workbench.views.jobs.model;

import org.rstudio.core.client.SessionServer;
import org.rstudio.studio.client.launcher.model.JobContainerUser;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherJob;
import org.rstudio.studio.client.server.ServerRequestCallback;

import java.util.List;

public interface JobLauncherServerOperationsPro
{
   void startLauncherJobStatusStream(String jobId, ServerRequestCallback<Boolean> callback);
   void stopLauncherJobStatusStream(String jobId, ServerRequestCallback<Boolean> callback);
   void refreshLauncherJobs(ServerRequestCallback<Void> callback);
   void resetLauncherJobs(ServerRequestCallback<Void> callback);
   void controlLauncherJob(String jobId, String operation, ServerRequestCallback<Boolean> callback);
   void submitLauncherJob(LauncherJob launcherJob, ServerRequestCallback<LauncherJob> callback);
   void launchSession(String sessionUrl, String username, LaunchSpec launchSpec,
                      ServerRequestCallback<Boolean> callback);
   void getJobs(List<String> fields, List<String> statuses, List<String> tags,
                ServerRequestCallback<List<LauncherJob>> callback);
   void updateSessionLaunchParams(String sessionId, LaunchSpec launchSpec,
                                  ServerRequestCallback<Void> callback);
   void validateJobsConfig(ServerRequestCallback<Boolean> callback);
   void getJobContainerUser(ServerRequestCallback<JobContainerUser> callback);
}

