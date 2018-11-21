/*
 * LauncherJobManagerPro.java
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

import com.google.inject.Inject;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.model.Session;

public class LauncherJobManagerPro extends LauncherJobManager
{
   @Inject
   public LauncherJobManagerPro(JobsServerOperations server,
                                Session session)
   {
      server_ = server;
      session_ = session;
   }

   @Override
   void startTrackingAllJobStatuses()
   {
      if (session_.getSessionInfo().getLauncherJobsEnabled())
      {
         server_.refreshLauncherJobs(new VoidServerRequestCallback());
         server_.startLauncherJobStatusStream("*", new VoidServerRequestCallback());
      }
   }
   
   @Override
   void stopTrackingAllJobStatuses()
   {
      if (session_.getSessionInfo().getLauncherJobsEnabled())
         server_.stopLauncherJobStatusStream("*", new VoidServerRequestCallback());
   }

   // injected
   private final JobsServerOperations server_;
   private final Session session_;
}
