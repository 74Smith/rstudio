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
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.WorkbenchContext;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.views.jobs.events.JobTypeSelectedEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobRunScriptEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobRunSelectionEvent;
import org.rstudio.studio.client.workbench.views.jobs.view.JobLauncherDialogPro;
import org.rstudio.studio.client.workbench.views.source.SourceWindowManager;
import org.rstudio.studio.client.workbench.views.source.model.SourceDocument;

public class LauncherJobManagerPro extends LauncherJobManager
                                   implements LauncherJobRunScriptEvent.Handler,
                                              LauncherJobRunSelectionEvent.Handler
{
   public interface Binder extends CommandBinder<Commands, LauncherJobManagerPro> {}

   @Inject
   public LauncherJobManagerPro(JobsServerOperations server,
                                EventBus events,
                                Commands commands,
                                Binder binder,
                                Provider<SourceWindowManager> pSourceManager,
                                Provider<WorkbenchContext> pWorkbench,
                                Session session)
   {
      server_ = server;
      events_ = events;
      pSourceManager_ = pSourceManager;
      pWorkbench_ = pWorkbench;
      session_ = session;
      
      binder.bind(commands, this);
      events.addHandler(LauncherJobRunScriptEvent.TYPE, this);
      events.addHandler(LauncherJobRunSelectionEvent.TYPE, this);
   }

   @Override
   void startTrackingAllJobStatuses()
   {
      if (session_.getSessionInfo().getLauncherJobsEnabled())
      {
         server_.refreshLauncherJobs(new VoidServerRequestCallback());
         server_.startLauncherJobStatusStream("*", new ServerRequestCallback<Boolean>()
         {
            @Override
            public void onResponseReceived(Boolean started)
            {
            }

            @Override
            public void onError(ServerError error)
            {
               Debug.logError(error);
            }
         });
      }
   }
   
   @Override
   void stopTrackingAllJobStatuses()
   {
      if (session_.getSessionInfo().getLauncherJobsEnabled())
      {
         server_.stopLauncherJobStatusStream("*", new ServerRequestCallback<Boolean>()
         {
            @Override
            public void onResponseReceived(Boolean started)
            {
            }
   
            @Override
            public void onError(ServerError error)
            {
               Debug.logError(error);
            }
         });
      }
   }
   
   @Override
   public void onLauncherJobRunScript(LauncherJobRunScriptEvent event)
   {
      showJobLauncherDialogPro(FileSystemItem.createFile(event.path()));
   }
   
   @Override
   public void onLauncherJobRunSelection(LauncherJobRunSelectionEvent event)
   {
      FileSystemItem path = null;
      if (event.path() != null)
         path = FileSystemItem.createFile(event.path());

      FileSystemItem workingDir = path == null ?
         pWorkbench_.get().getCurrentWorkingDir() : path.getParentPath();

      showJobLauncherDialogPro(path, workingDir, event.code());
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

      showJobLauncherDialogPro(FileSystemItem.createFile(script));
   }
   
  
   // Private methods ---------------------------------------------------------
   
   private void showJobLauncherDialogPro(FileSystemItem path, FileSystemItem workingDir, String code)
   {
      String name = (path == null ? "Current" : path.getName()) + " selection";
      JobLauncherDialogPro dialog = new JobLauncherDialogPro("Run Selection as Launcher Job",
            name,
            path,
            workingDir,
            code,
            spec ->
            {
               // broadcast type of job the user chose to run
               events_.fireEvent(new JobTypeSelectedEvent(JobConstants.JOB_TYPE_LAUNCHER));

               // TODO - tell the launcher to start running this job
               RStudioGinjector.INSTANCE.getGlobalDisplay().showMessage(
                     GlobalDisplay.MSG_INFO,
                     "Not Yet Implemented",
                     "This is a work in progress.");
            }
      );
      dialog.showModal();
   }
   
   private void showJobLauncherDialogPro(FileSystemItem path)
   {
      JobLauncherDialogPro dialog = new JobLauncherDialogPro("Run Script as Launcher Job",
            path.getName(),
            path,
            spec ->
            {
               // check to see if we know the encoding of this document
               SourceDocument doc = pSourceManager_.get().getDocFromPath(spec.path);
               if (doc != null &&
                   !StringUtil.isNullOrEmpty(doc.getEncoding()))
               {
                  spec.encoding = doc.getEncoding();
               }
   
               // broadcast type of job the user chose to run
               events_.fireEvent(new JobTypeSelectedEvent(JobConstants.JOB_TYPE_LAUNCHER));

               // TODO -- tell the launcher to start running this job
               RStudioGinjector.INSTANCE.getGlobalDisplay().showMessage(
                     GlobalDisplay.MSG_INFO,
                     "Not Yet Implemented",
                     "This is a work in progress.");
            });
      dialog.showModal();
   }
 
   // injected
   private final EventBus events_;
   private final JobsServerOperations server_;
   private final Provider<SourceWindowManager> pSourceManager_;
   private final Provider<WorkbenchContext> pWorkbench_;
   private final Session session_;
}
