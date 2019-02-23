/*
 * LauncherJobsPresenter.java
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

package org.rstudio.studio.client.workbench.views.jobs;

import org.rstudio.core.client.Debug;
import org.rstudio.core.client.JsArrayUtil;
import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UIPrefs;
import org.rstudio.studio.client.workbench.views.BasePresenter;
import org.rstudio.studio.client.workbench.views.jobs.events.JobUpdatedEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.JobElapsedTickEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.JobExecuteActionEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.JobInitEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.JobOutputEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.JobSelectionEvent;
import org.rstudio.studio.client.workbench.views.jobs.events.JobsPresenterEventHandlers;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;
import org.rstudio.studio.client.workbench.views.jobs.model.JobConstants;
import org.rstudio.studio.client.workbench.views.jobs.model.JobManager;
import org.rstudio.studio.client.workbench.views.jobs.model.JobOutput;
import org.rstudio.studio.client.workbench.views.jobs.model.JobsServerOperations;
import org.rstudio.studio.client.workbench.views.jobs.model.LauncherJobManager;
import org.rstudio.studio.client.workbench.views.jobs.view.JobsDisplayWorkbenchView;

import com.google.gwt.core.client.JsArray;
import com.google.gwt.user.client.Command;
import com.google.inject.Inject;
import com.google.inject.Provider;

import java.util.ArrayList;
import java.util.List;

public class LauncherJobsPresenter extends BasePresenter
                                   implements JobsPresenterEventHandlers
{
   public interface Display extends JobsDisplayWorkbenchView
   {
      void refreshPaneStatusMessage();
   }
   
   public interface Binder extends CommandBinder<Commands, LauncherJobsPresenter> {}
   
   @Inject
   public LauncherJobsPresenter(Display display,
                                JobsServerOperations server,
                                Binder binder,
                                Commands commands,
                                GlobalDisplay globalDisplay,
                                Provider<JobManager> pJobManager,
                                UIPrefs uiPrefs,
                                EventBus eventBus,
                                LauncherJobManager launcherJobManager)
   {
      super(display);
      display_ = display;
      server_ = server;
      globalDisplay_ = globalDisplay;
      pJobManager_ = pJobManager;
      uiPrefs_ = uiPrefs;
      eventBus_ = eventBus;
      commands_ = commands;
      launcherJobManager_ = launcherJobManager;
      binder.bind(commands, this);
   
      commands_.hideCompletedJobs().setChecked(uiPrefs.hideCompletedJobs().getValue());
      
      // register handler for hide completed jobs pref
      uiPrefs_.hideCompletedJobs().addValueChangeHandler(hide ->
      {
         display_.refreshPaneStatusMessage();
         commands_.hideCompletedJobs().setChecked(hide.getValue());
      });
    }

   @Override
   public void onJobUpdated(JobUpdatedEvent event)
   {
      if (isSupportedJobType(event.getData().job.type))
      {
         display_.updateJob(event.getData().type, event.getData().job);
      }
   }

   @Override
   public void onJobInit(JobInitEvent event)
   {
      // make an array of all the jobs on the server
      ArrayList<Job> jobs = new ArrayList<>();
      if (event.state() != null)
      {
         for (String id : event.state().iterableKeys())
         {
            Job job = event.state().getElement(id);
            if (!isSupportedJobType(job.type))
               continue;
      
            jobs.add(event.state().getElement(id));
         }
      }
      setJobState(jobs);
   }
   
   @Override
   public void onJobOutput(JobOutputEvent event)
   {
      Job job = pJobManager_.get().getJob(event.getData().id());
      if (isSupportedJobType(job.type))
      {
         display_.addJobOutput(event.getData().id(), event.getData().type(), event.getData().output());
      }
   }
   
   @Override
   public void onJobSelection(final JobSelectionEvent event)
   {
      Job job = pJobManager_.get().getJob(event.id());
      if (!isSupportedJobType(job.type))
         return;
   
      if (JsArrayUtil.jsArrayStringContains(job.actions, JobConstants.ACTION_INFO))
      {
         if (event.selected())
            eventBus_.fireEvent(new JobExecuteActionEvent(event.id(), JobConstants.ACTION_INFO));
      }
      else
      {
         if (event.selected())
         {
            selectJob(event.id(), event.animate());
         }
         else
         {
            unselectJob(event.id(), event.animate());
         }
      }
   }
   
   @Override
   public void onJobElapsedTick(JobElapsedTickEvent event)
   {
      display_.syncElapsedTime(event.timestamp());
   }
   
   @Override
   public void onBeforeUnselected()
   {
      super.onBeforeUnselected();
      launcherJobManager_.stopTrackingAllJobStatuses();
   }
   
   @Override
   public void onBeforeSelected()
   {
      super.onBeforeSelected();
      launcherJobManager_.startTrackingAllJobStatuses();
   }
   
   public void confirmClose(Command onConfirmed)
   {
      // launcher jobs are not tied to the session so always ok to close
      display_.setShowTabPref(false);
      onConfirmed.execute();
   }
   
   @Handler
   public void onActivateLauncherJobs()
   {
      display_.bringToFront();
   }
   
   @Handler
   public void onHideCompletedJobs()
   {
      boolean newValue = !uiPrefs_.hideCompletedJobs().getValue();
      uiPrefs_.hideCompletedJobs().setGlobalValue(newValue);
      uiPrefs_.writeUIPrefs();
   }
   
   // Private methods ---------------------------------------------------------
   
   public boolean isSupportedJobType(int jobType)
   {
      return jobType == JobConstants.JOB_TYPE_LAUNCHER;
   }
   
   private void setJobState(List<Job> jobs)
   {
      display_.setInitialJobs(jobs);
   }
   
   private void unselectJob(final String id, boolean animate)
   {
      server_.setJobListening(id, false, new ServerRequestCallback<JsArray<JobOutput>>()
      {
         @Override
         public void onResponseReceived(JsArray<JobOutput> output)
         {
            display_.hideJobOutput(id, animate);
         }
         
         @Override
         public void onError(ServerError error)
         {
            // if we couldn't turn off listening on the server, it's not a big
            // deal (we'll ignore output from the job if we don't recognize it),
            // so hide the output anyway and don't complain to the user
            display_.hideJobOutput(id, animate);
            Debug.logError(error);
         }
      });
   }
   
   private void selectJob(final String id, boolean animate)
   {
      server_.setJobListening(id, true, new ServerRequestCallback<JsArray<JobOutput>>()
      {
         @Override
         public void onResponseReceived(JsArray<JobOutput> output)
         {
            display_.showJobOutput(id, output, animate);
         }
         
         @Override
         public void onError(ServerError error)
         {
            // CONSIDER: this error is unlikely, but it'd be nicer to show the
            // job output anyway, with a non-modal error in it
            globalDisplay_.showErrorMessage("Cannot retrieve job output",
                  error.getMessage());
         }
      });
   }
   
   private final JobsServerOperations server_;
   private final Display display_;
   private final GlobalDisplay globalDisplay_;
   private final Provider<JobManager> pJobManager_;
   private final UIPrefs uiPrefs_;
   private final Commands commands_;
   private final EventBus eventBus_;
   private final LauncherJobManager launcherJobManager_;
}
