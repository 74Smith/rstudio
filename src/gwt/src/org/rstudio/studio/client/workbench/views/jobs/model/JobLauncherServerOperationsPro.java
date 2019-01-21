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

import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsArray;
import org.rstudio.core.client.js.JsObject;
import org.rstudio.studio.client.server.ServerRequestCallback;

import java.util.List;

public interface JobLauncherServerOperationsPro
{
   void startLauncherJobStatusStream(String jobId, ServerRequestCallback<Boolean> callback);
   void stopLauncherJobStatusStream(String jobId, ServerRequestCallback<Boolean> callback);
   void refreshLauncherJobs(ServerRequestCallback<Void> callback);
   void controlLauncherJob(String jobId, String operation, ServerRequestCallback<Boolean> callback);

   void submitLauncherJob(JavaScriptObject launcherJob, // LauncherJob as JavaScriptObject
                          ServerRequestCallback<Boolean> callback);
   
   void launchSession(String sessionUrl,
                      String username,
                      JavaScriptObject launchSpec, // LaunchSpec as JavaScriptObject
                      ServerRequestCallback<Boolean> callback);
   
   void getJobs(List<String> fields, List<String> statuses, List<String> tags,
                ServerRequestCallback<JsArray<JsObject>> callback);
}

