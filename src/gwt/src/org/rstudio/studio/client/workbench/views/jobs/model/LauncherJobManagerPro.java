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
import com.google.inject.Provider;
import org.rstudio.core.client.Debug;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.views.jobs.events.JobTypeSelectedEvent;
import org.rstudio.studio.client.workbench.views.jobs.view.JobLauncherDialogPro;
import org.rstudio.studio.client.workbench.views.source.SourceWindowManager;
import org.rstudio.studio.client.workbench.views.source.model.SourceDocument;

public class LauncherJobManagerPro extends LauncherJobManager
{
   public interface Binder extends CommandBinder<Commands, LauncherJobManagerPro> {}

   @Inject
   public LauncherJobManagerPro(JobsServerOperations server,
                                EventBus events,
                                Commands commands,
                                Binder binder,
                                Provider<SourceWindowManager> pSourceManager,
                                Session session)
   {
      server_ = server;
      events_ = events;
      pSourceManager_ = pSourceManager;
      session_ = session;
      
      binder.bind(commands, this);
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

   // Command handlers -------------------------------------------------------
   
   @Handler
   public void onStartLauncherJob()
   {
      // the default is to ask the user to supply a path to a script to run, but
      // if currently open file in the editor happens to be a .R script, we
      // default to that.
      String script = "";
      String path = pSourceManager_.get().getCurrentDocPath();
      if (!StringUtil.isNullOrEmpty(path) &&
          FileSystemItem.getExtensionFromPath(path).toLowerCase() == ".r")
      {
         script = path;
      }

      showJobLauncherDialog(FileSystemItem.createFile(script));
   }
   
   @Handler
   public void onSourceAsLauncherJob()
   {
   }
   
   // Private methods ---------------------------------------------------------
   
   private void showJobLauncherDialog(FileSystemItem path)
   {
      JobLauncherDialogPro dialog = new JobLauncherDialogPro("Run Script as Job",
            path.getName(),
            path,
            spec ->
            {
               // check to see if we know the encoding of this document
               SourceDocument doc = pSourceManager_.get().getDocFromPath(spec.path());
               if (doc != null &&
                   !StringUtil.isNullOrEmpty(doc.getEncoding()))
               {
                  spec.setEncoding(doc.getEncoding());
               }
   
               // broadcast type of job the user chose to run
               events_.fireEvent(new JobTypeSelectedEvent(JobConstants.JOB_TYPE_LAUNCHER));

               // tell the server to start running this script
               server_.startJob(spec, new ServerRequestCallback<String>() {
                  @Override
                  public void onError(ServerError error)
                  {
                     Debug.logError(error);
                  }
               });
            });
      dialog.showModal();
   }
 
   // injected
   private final EventBus events_;
   private final JobsServerOperations server_;
   private final Provider<SourceWindowManager> pSourceManager_;
   private final Session session_;
}
