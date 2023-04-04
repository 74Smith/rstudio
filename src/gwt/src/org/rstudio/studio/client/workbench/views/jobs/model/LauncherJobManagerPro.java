/*
 * LauncherJobManagerPro.java
 *
 * Copyright (C) 2022 by RStudio, PBC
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

import com.google.gwt.core.client.JsArrayInteger;
import com.google.gwt.core.client.JsonUtils;
import org.rstudio.core.client.SessionServer;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.application.events.LauncherServerEvent;
import org.rstudio.studio.client.application.events.LauncherServerHandler;
import org.rstudio.studio.client.server.ServerRequestCallback;

import com.google.gwt.user.client.Timer;
import com.google.inject.Inject;
import com.google.inject.Provider;
import org.rstudio.core.client.Debug;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.MessageDialog;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.launcher.model.EnvironmentValue;
import org.rstudio.studio.client.launcher.model.JobContainerUser;
import org.rstudio.studio.client.launcher.model.LauncherJob;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.server.remote.RemoteServerPro;
import org.rstudio.studio.client.workbench.WorkbenchContext;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobRunScriptEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobRunSelectionEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.LauncherJobStopEvent;
import org.rstudio.studio.client.workbench.views.jobs.view.JobLauncherDialog;
import org.rstudio.studio.client.workbench.views.jobs.view.JobLauncherDialogPro;
import org.rstudio.studio.client.workbench.views.source.SourceWindowManager;

import javax.inject.Singleton;
import java.util.List;
import java.util.Optional;

@Singleton
public class LauncherJobManagerPro extends LauncherJobManager
                                   implements LauncherJobRunScriptEvent.Handler,
                                              LauncherJobRunSelectionEvent.Handler,
                                              LauncherJobStopEvent.Handler,
                                              LauncherServerHandler
{
   public interface Binder extends CommandBinder<Commands, LauncherJobManagerPro> {}

   @Inject
   public LauncherJobManagerPro(RemoteServerPro serverPro,
                                ApplicationServerOperations server,
                                EventBus events,
                                Commands commands,
                                Binder binder,
                                Provider<SourceWindowManager> pSourceManager,
                                Provider<WorkbenchContext> pWorkbench,
                                Session session,
                                Provider<JobManager> pJobManager)
   {
      serverPro_ = serverPro;
      server_ = server;
      events_ = events;
      pSourceManager_ = pSourceManager;
      pWorkbench_ = pWorkbench;
      session_ = session;
      commands_ = commands;
      pJobManager_ = pJobManager;

      binder.bind(commands, this);
      events.addHandler(LauncherJobRunScriptEvent.TYPE, this);
      events.addHandler(LauncherJobRunSelectionEvent.TYPE, this);
      events.addHandler(LauncherJobStopEvent.TYPE, this);
      events.addHandler(LauncherServerEvent.TYPE, this);

      pingTimer_ = new Timer() {

         @Override
         public void run()
         {
            // Send a ping to prevent session from suspending when Jobs pane is
            // open and there are non-completed launcher jobs.
            if (activeLauncherJobs() > 0)
            {
               server_.ping(new VoidServerRequestCallback());
            }
         }
      };
   }

   @Override
   public void startTrackingAllJobStatuses()
   {
      if (Desktop.hasDesktopFrame() && sessionServer_ != null)
      {
         Desktop.getFrame().startLauncherJobStatusStream("*");
         pingTimer_.scheduleRepeating(30000);
      }
      else
      {
         validateJobsConfig(() ->
         {
            serverPro_.refreshLauncherJobs(new ServerRequestCallback<Void>()
            {
               @Override
               public void onResponseReceived(Void response)
               {
                  // no action to take
               }

               @Override
               public void onError(ServerError error)
               {
                  Debug.logError(error);
               }
            });

            serverPro_.startLauncherJobStatusStream("*", new ServerRequestCallback<Boolean>()
            {
               @Override
               public void onResponseReceived(Boolean started)
               {
                  // ping every 30 seconds (session suspension inactivity timeout is in minutes)
                  pingTimer_.scheduleRepeating(30000);
               }

               @Override
               public void onError(ServerError error)
               {
                  Debug.logError(error);
               }
            });
         });
      }
   }

   @Override
   public void stopTrackingAllJobStatuses()
   {
      pingTimer_.cancel();

      if (Desktop.hasDesktopFrame() && sessionServer_ != null)
      {
         Desktop.getFrame().stopLauncherJobStatusStream("*");
      }
      else
      {
         validateJobsConfig(() -> {
            serverPro_.stopLauncherJobStatusStream("*", new ServerRequestCallback<Boolean>() {
               @Override
               public void onResponseReceived(Boolean started) {
               }

               @Override
               public void onError(ServerError error) {
                  Debug.logError(error);
               }
            });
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

   @Override
   public void controlLauncherJob(String jobId, String operation, ServerRequestCallback<Boolean> callback)
   {
      if (Desktop.hasDesktopFrame() && sessionServer_ != null)
      {
         Desktop.getFrame().controlLauncherJob(jobId, operation);
      }
      else
      {
         serverPro_.controlLauncherJob(jobId, operation, callback);
      }
   }

   @Override
   public void onLauncherJobStop(LauncherJobStopEvent event)
   {
      switch(event.getState())
      {
         case JobConstants.STATE_IDLE:
            cancelJob(event.getJobId());
            break;
         case JobConstants.STATE_RUNNING:
            stopJob(event.getJobId());
            break;
         default:
            break;
      }
   }

   @Override
   public void reset(SessionServer server)
   {
      // resets the state of this launcher object and its dependencies
      // in preparation for connecting to a different launcher server
      if (Desktop.isRemoteDesktop())
      {
         Desktop.getFrame().getSessionServer(sessionServer -> {
            if (sessionServer.getName() == server.getName())
            {
               // if we are connecting to the session server this session is running in,
               // then clear it so we send RPCs through the traditional RPC mechanism
               // otherwise, we will route calls through the desktop frame itself
               sessionServer_ = null;
            }
            else
            {
               sessionServer_ = server;
            }

            resetJobs();
         });
      }
      else
      {
         sessionServer_ = server;
         resetJobs();
      }
   }

   @Override
   public SessionServer getSessionServer()
   {
      return sessionServer_;
   }

   // Command handlers -------------------------------------------------------

   @Handler
   public void onStartWorkbenchJob()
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

   public void onLauncherServerEvent(LauncherServerEvent event)
   {
      switch (event.eventType())
      {
         case JobStatusStreamFailure:
            Debug.logWarning("Job status stream failed to start");
            break;

         case JobControlFailure:
            Debug.logWarning("Failed to perform control job operation");
            break;

         case JobSubmitFailure:
            RStudioGinjector.INSTANCE.getGlobalDisplay().showMessage(
                  GlobalDisplay.MSG_ERROR,
                  "Error",
                  "Unable to start the job.");
            break;

         case GetContainerUserSuccess:
            String details = event.details();
            try
            {
               JobContainerUser user = JsonUtils.safeEval(details);

               if (launcherJob_ != null)
               {
                  submitContainerJob(launcherJob_, user.runAsUserId(), user.runAsGroupId(), user.supplementalGroupIds(), user.homeDir());
                  launcherJob_ = null;
               }
               else if (pendingJobLauncherDialogInfo_ != null)
               {
                  Desktop.getFrame().getProxyPortNumber(portNumber -> {
                     String rpcUrlPrefix = "http://localhost:" + portNumber + "/rpc_route";
                     if (pendingJobLauncherDialogInfo_.path() == null)
                     {
                        new JobLauncherDialogPro("Run Script as Launcher Job",
                              JobLauncherDialog.JobSource.Script,
                              user.username(),
                              pendingJobLauncherDialogInfo_.path(),
                              session_.getSessionInfo().getRVersionsInfo(),
                              this::submitJob,
                              rpcUrlPrefix,
                              sessionServer_).showModal();
                     }
                     else
                     {
                        new JobLauncherDialogPro("Run Selection as Launcher Job",
                              JobLauncherDialog.JobSource.Selection,
                              user.username(),
                              pendingJobLauncherDialogInfo_.path(),
                              session_.getSessionInfo().getRVersionsInfo(),
                              pendingJobLauncherDialogInfo_.workingDir(),
                              pendingJobLauncherDialogInfo_.code(),
                              this::submitJob,
                              rpcUrlPrefix,
                              sessionServer_).showModal();
                     }
                  });

               }
            }
            catch (java.lang.IllegalArgumentException ex)
            {
               Debug.logException(ex);
               displayContainerUserError();
            }
            break;

         case GetContainerUserFailure:
            displayContainerUserError();
            break;

         case JobsEnabled:
            if (jobOperation_ != null)
            {
               jobOperation_.run();
               jobOperation_ = null;
            }
            break;

         case LauncherServerSettingsChanged:
            Desktop.getFrame().getLauncherServer(server ->
            {
               // Update the session server when settings are changed
               // this will ensure that the user can modify path mappings on the fly
               // without having to change connected server or restart the desktop entirely
               sessionServer_ = server;
            });
            break;
      }
   }

   // Private methods ---------------------------------------------------------

   private void displayContainerUserError()
   {
      RStudioGinjector.INSTANCE.getGlobalDisplay().showMessage(
            GlobalDisplay.MSG_ERROR,
            "Error",
            "Unable to get user info.");
   }

   private void resetJobs()
   {
      serverPro_.resetLauncherJobs(new ServerRequestCallback<Void>()
      {
         @Override
         public void onResponseReceived(Void response)
         {
            stopTrackingAllJobStatuses();
            startTrackingAllJobStatuses();
         }

         @Override
         public void onError(ServerError error)
         {
            Debug.logError(error);
         }
      });
   }

   private void submitLauncherJob(LauncherJob launcherJob)
   {
      if (Desktop.hasDesktopFrame() && sessionServer_ != null)
      {
         Desktop.getFrame().submitLauncherJob(launcherJob);
      }
      else
      {
         serverPro_.submitLauncherJob(launcherJob, new ServerRequestCallback<LauncherJob>() {
            @Override
            public void onResponseReceived(LauncherJob result) {
               // show pane
               commands_.activateWorkbenchJobs().execute();
            }

            @Override
            public void onError(ServerError error) {
               RStudioGinjector.INSTANCE.getGlobalDisplay().showMessage(
                     GlobalDisplay.MSG_ERROR,
                     "Error",
                     "Unable to start the job.");
               Debug.logError(error);
            }
         });
      }
   }

   private void submitJob(LauncherJob launcherJob)
   {
      if (launcherJob.container == null || StringUtil.isNullOrEmpty(launcherJob.container.image))
      {
         submitLauncherJob(launcherJob);
         return;
      }

      // populate container owner details
      if (Desktop.hasDesktopFrame() && sessionServer_ != null)
      {
         launcherJob_ = launcherJob;
         Desktop.getFrame().getJobContainerUser();
      }
      else
      {
         serverPro_.getJobContainerUser(new ServerRequestCallback<JobContainerUser>() {

            @Override
            public void onResponseReceived(JobContainerUser response) {
               submitContainerJob(launcherJob, response.runAsUserId(), response.runAsGroupId(), response.supplementalGroupIds(), response.homeDir());
            }

            @Override
            public void onError(ServerError error) {
               displayContainerUserError();
               Debug.logError(error);
            }
         });
      }
   }

   private void submitContainerJob(LauncherJob launcherJob, int userId, int groupId, JsArrayInteger supplementalGroupIds, String homeDir)
   {
      launcherJob.container.runAsUserId = userId;
      launcherJob.container.runAsGroupId = groupId;
      launcherJob.container.supplementalGroupIds = supplementalGroupIds;

      // container won't have a $HOME, we assume it is mounted in same location in
      // container as on the session's machine/container; we believe this will cover the 99%
      // case; in future we might need UI affordance for customizing mounts when submitting
      // a job and/or query the launcher-mounts to determine the correct mapping
      EnvironmentValue home = new EnvironmentValue();
      home.name = "HOME";
      home.value = homeDir;
      launcherJob.setEnvironmentValue(home);
      submitLauncherJob(launcherJob);
   }

   private void showJobLauncherDialogPro(FileSystemItem path, FileSystemItem workingDir, String code)
   {
      validateJobsConfig(() -> {
         if (Desktop.hasDesktopFrame() && sessionServer_ != null)
         {
            pendingJobLauncherDialogInfo_ = new PendingJobLauncherDialogInfo(path, workingDir, code);
            Desktop.getFrame().getJobContainerUser();
         }
         else
         {
            new JobLauncherDialogPro("Run Selection as Workbench Job",
                  JobLauncherDialog.JobSource.Selection,
                  session_.getSessionInfo().getSystemUsername(),
                  path,
                  session_.getSessionInfo().getRVersionsInfo(),
                  workingDir,
                  code,
                  this::submitJob).showModal();
         }
      });
   }

   private void showJobLauncherDialogPro(FileSystemItem path)
   {
      validateJobsConfig(() -> {
         if (Desktop.hasDesktopFrame() && sessionServer_ != null)
         {
            pendingJobLauncherDialogInfo_ = new PendingJobLauncherDialogInfo(path);
            Desktop.getFrame().getJobContainerUser();
         }
         else
         {
            new JobLauncherDialogPro("Run Script as Workbench Job",
                  JobLauncherDialog.JobSource.Script,
                  session_.getSessionInfo().getSystemUsername(),
                  path,
                  session_.getSessionInfo().getRVersionsInfo(),
                  this::submitJob).showModal();
         }
      });
   }

   private class PendingJobLauncherDialogInfo
   {
      public PendingJobLauncherDialogInfo(FileSystemItem path, FileSystemItem workingDir, String code)
      {
         path_ = path;
         workingDir_ = workingDir;
         code_ = code;
      }

      public PendingJobLauncherDialogInfo(FileSystemItem path)
      {
         path_ = path;
         workingDir_ = null;
         code_ = null;
      }

      public FileSystemItem path() { return path_; }
      public FileSystemItem workingDir() { return workingDir_; }
      public String code() { return code_; }

      private final FileSystemItem path_;
      private final FileSystemItem workingDir_;
      private final String code_;
   }

   /**
    * Attempt to cancel a job that hasn't started yet.
    * @param jobId
    */
   private void cancelJob(String jobId)
   {
      controlLauncherJob(jobId, "cancel", new ServerRequestCallback<Boolean>()
      {
         @Override
         public void onResponseReceived(Boolean result)
         {
         }

         @Override
         public void onError(ServerError error)
         {
            // if the job switches to running after we queried its state
            // the "cancel" will return this error code; we treat this
            // rare case as a no-op; if user hits the Stop button again it
            // will go down the other path and issue "stop" or "kill"
            if (error.getCode() != ServerError.TRANSMISSION)
               Debug.logError(error);
         }
      });
   }

   /**
    * Prompt to Stop or Kill a running job.
    */
   private void stopJob(String jobId)
   {
      RStudioGinjector.INSTANCE.getGlobalDisplay().showYesNoMessage(
         MessageDialog.QUESTION,
         "Stop Workbench Job",
         "Do you want to stop the job?\n\nNote: Force Kill should only be used if job is failing to stop.",
         true, /*includeCancel*/
         () -> stopJob(jobId, false), // yes
         () -> stopJob(jobId, true),  // no
         () -> {}, // cancel
         "Stop Job", // yes
         "Force Kill Job", // no
         true /*yesIsDefault*/);
   }

   /**
    *  Tell launcher to stop or kill a job
    */
   private void stopJob(String jobId, boolean kill)
   {
      String jobControlOperation = kill ? "kill" : "stop";
      controlLauncherJob(jobId, jobControlOperation, new ServerRequestCallback<Boolean>()
      {
         @Override
         public void onResponseReceived(Boolean result)
         {
         }

         @Override
         public void onError(ServerError error)
         {
            Debug.logError(error);
         }
      });
   }

   /**
    * If the system isn't configured correctly for running Workbench jobs, but the feature
    * is enabled, we don't want keep trying launcher calls during this session as it will
    * log lots of redundant errors. Also want to give user an indication that something
    * isn't set up correctly if they try to use the feature.
    *
    * The problem we are watching for is when the rsession cannot talk to the rserver.
    * Failure here typically means the launcher-sessions-callback-address wasn't set, or was
    * set incorrect, in rserver.conf.
    *
    * Also includes a timeout for cases where the misconfiguration results in a hanging
    * network call attempt between rsession and (incorrectly set) rserver. There we want
    * to show an error.
    * 
    * Other problems, such as improperly configured mounts, aren't caught by this check.
    */
   private void validateJobsConfig(Runnable operation)
   {
      if (Desktop.hasDesktopFrame() && sessionServer_ != null)
      {
         jobOperation_ = operation;
         Desktop.getFrame().validateJobsConfig();
         return;
      }

      if (!session_.getSessionInfo().getWorkbenchJobsEnabled())
      {
         // we don't consider this a failure, so don't need to show message
         return;
      }

      if (ableToInvokeLauncher_.isPresent())
      {
         if (ableToInvokeLauncher_.get())
            operation.run();
         else
            if (launcherError_.isPresent())
            {
               // Use error specific messages
               switch(launcherError_.get())
               {
                  case ServerError.REDIRECT_ERROR:
                     onLauncherRedirect();
                     break;
                  // Default generic error
                  default:
                     onLauncherConfigError();
               }
            } else {
               onLauncherConfigError();
            }
         return;
      }

      if (checkingFeatureConfig_)
      {
         // Avoid overlapping checks; this will discard the command that requested this
         // check, but this is only a concern in a misconfiguration scenario where
         // there's a long server timeout and user is mashing buttons before the error
         // message is shown.
         return;
      }

      // haven't verified communication between session and server yet; reminder that this
      // is all single-threaded so no need for locks of any sort
      final ServerRequestCallback<Boolean> rpcRequestCallback = 
            new ServerRequestCallback<Boolean>()
      {
         @Override
         public void onResponseReceived(Boolean response)
         {
            cancelTimeoutTimer();
            checkingFeatureConfig_ = false;
            ableToInvokeLauncher_ = Optional.of(response);
            if (response)
               operation.run();
            else
               onLauncherConfigError();
         }

         @Override
         public void onError(ServerError error)
         {
            cancelTimeoutTimer();
            Debug.log("Unexpected error received while validating job launcher config. " + error.getCode() + " : " + error.getMessage());
            checkingFeatureConfig_ = false;
            ableToInvokeLauncher_ = Optional.of(false);

            if(error.getCode() == ServerError.REDIRECT_ERROR) {
               launcherError_ = Optional.of(error.getCode());
               onLauncherRedirect();
            } else {
               onLauncherConfigError();
            }
         }
      };

      checkingFeatureConfig_ = true;
      serverPro_.validateJobsConfig(rpcRequestCallback);

      callTimeout_ = new Timer()
      {
         @Override
         public void run()
         {
            // cancel our request
            rpcRequestCallback.cancel();

            checkingFeatureConfig_ = false;
            ableToInvokeLauncher_ = Optional.of(false);
            onLauncherConfigError();
         }
      };
      callTimeout_.schedule(3500); // 3.5 second timeout
   }

   private void onLauncherRedirect()
   {
      if (launcherConfigErrorShown_)
         return;

      launcherConfigErrorShown_ = true;
      RStudioGinjector.INSTANCE.getGlobalDisplay().showMessage(
            GlobalDisplay.MSG_ERROR,
            "Configuration Error",
            "The Workbench Jobs feature is not configured correctly. As a result, the Workbench Jobs feature has been disabled for this session.\n\n" +
            "Received a redirect request from the server which is not implemented.\n\n" +
            "This is often because launcher-sessions-callback-address was an http address when it should be https.\n\n"  +
            "Please verify the value of the launcher-sessions-callback-address setting in rserver.conf or contact your system administrator for assistance.");
   }

   private void onLauncherConfigError()
   {
      if (launcherConfigErrorShown_) // only show the first time
         return;

      launcherConfigErrorShown_ = true;
      RStudioGinjector.INSTANCE.getGlobalDisplay().showMessage(
            GlobalDisplay.MSG_ERROR,
            "Configuration Error",
            "The Workbench Jobs feature is not configured correctly. As a result, the Workbench Jobs feature has been disabled for this session.\n\n" +
            "Have your administrator validate the launcher-sessions-callback-address "  +
            "value in /etc/rstudio/rserver.conf.");
   }

   private void cancelTimeoutTimer()
   {
      if (callTimeout_ != null)
      {
         callTimeout_.cancel();
         callTimeout_ = null;
      }
   }

   public long activeLauncherJobs()
   {
      List<Job> jobs = pJobManager_.get().getJobs();

      // count of running or idle launcher jobs
      return jobs.stream()
            .filter(t -> t.type == JobConstants.JOB_TYPE_LAUNCHER &&
                  (t.state == JobConstants.STATE_RUNNING ||
                        t.state == JobConstants.STATE_IDLE)).count();
   }
   private Optional<Boolean> ableToInvokeLauncher_ = Optional.empty();
   private Optional<Integer> launcherError_ = Optional.empty();
   private boolean checkingFeatureConfig_ = false;
   private boolean launcherConfigErrorShown_ = false;
   private Timer callTimeout_;

   private final Timer pingTimer_;

   private SessionServer sessionServer_;
   private LauncherJob launcherJob_;
   private Runnable jobOperation_;
   private PendingJobLauncherDialogInfo pendingJobLauncherDialogInfo_;

   // injected
   private final EventBus events_;
   private final RemoteServerPro serverPro_;
   private final ApplicationServerOperations server_;
   private final Provider<SourceWindowManager> pSourceManager_;
   private final Provider<WorkbenchContext> pWorkbench_;
   private final Session session_;
   private final Commands commands_;
   private final Provider<JobManager> pJobManager_;
}
