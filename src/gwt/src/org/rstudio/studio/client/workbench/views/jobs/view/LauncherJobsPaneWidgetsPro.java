/*
 * LauncherJobsPaneWidgetsPro.java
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
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;
import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.core.client.widget.SlidingLayoutPanel;
import org.rstudio.core.client.widget.Toolbar;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.icons.StandardIcons;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UIPrefsAccessor;
import org.rstudio.studio.client.workbench.views.jobs.events.JobSelectionEvent;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;
import org.rstudio.studio.client.workbench.views.jobs.model.JobConstants;

import java.util.List;

public class LauncherJobsPaneWidgetsPro extends LauncherJobsPaneWidgets
{
   public interface Binder extends CommandBinder<Commands, LauncherJobsPaneWidgetsPro> {}
   
   @Inject
   public LauncherJobsPaneWidgetsPro(final Commands commands,
                                     Binder commandBinder,
                                     EventBus events,
                                     LauncherJobsList list,
                                     LauncherJobSortMenu sortMenu)
   {
      commands_ = commands;
      events_ = events;
      list_ = list;
      sortMenu_ = sortMenu;
   
      commandBinder.bind(commands, this);
      
      toolbar_ = new Toolbar();
      allJobs_ = new ToolbarButton(
            commands_.helpBack().getImageResource(), evt ->
      {
         // deselect current job
         events_.fireEvent(new JobSelectionEvent(current_,
               JobConstants.JOB_TYPE_LAUNCHER, false, true));
      });
      
      allJobs_.setTitle("View all launcher jobs");
      installMainToolbar();
   }
   
   @Override
   public Widget createMainWidget()
   {
      output_ = new JobOutputPanel();

      panel_ = new SlidingLayoutPanel(list_, output_);
      panel_.addStyleName("ace_editor_theme");

      return panel_;
   }
   
   @Override
   public void installJobToolbar()
   {
      toolbar_.removeAllWidgets();
      toolbar_.addLeftWidget(allJobs_);

      // if we're currently tracking a job:
      if (current_ != null)
      {
         // show the progress bar if the job hasn't been completed yet
         Job job = list_.getJob(current_);

         // clear previous progress
         if (progress_ != null)
            toolbar_.removeLeftWidget(progress_);
         
         // show progress
         progress_ = new JobProgress();
         toolbar_.addLeftWidget(progress_);
         progress_.showJob(job);
      }
   }
   
   @Override
   public void installMainToolbar()
   {
      toolbar_.removeAllWidgets();
      toolbar_.addLeftWidget(commands_.startLauncherJob().createToolbarButton());
      toolbar_.addLeftSeparator();
      
      // Sort
      StandardIcons icons = StandardIcons.INSTANCE;
      
      sortButton_ = new ToolbarButton(
            sortMenu_.getCurrentSortName(),
            new ImageResource2x(icons.more_actions2x()),
            sortMenu_);
   
      toolbar_.addLeftWidget(sortButton_);
      toolbar_.addRightWidget(commands_.refreshLauncherJobsList().createToolbarButton());
      
      progress_ = null;
   }
   
   @Override
   public void removeProgressWidget()
   {
      if (progress_ != null)
      {
         toolbar_.removeLeftWidget(progress_);
         progress_ = null;
      }
   }
   
   @Override
   public String getCurrent()
   {
      return current_;
   }
   
   @Override
   public void setCurrent(String current)
   {
      current_ = current;
   }
   
   @Override
   public boolean isCurrent(String id)
   {
      return (current_ != null && id == current_);
   }
   
   @Override
   public void updateProgress(int timestamp)
   {
      if (progress_ != null)
      {
         progress_.updateElapsed(timestamp);
      }
   }

   @Override
   public void showProgress(Job job)
   {
      if (progress_ == null)
      {
         progress_ = new JobProgress();
         toolbar_.addLeftWidget(progress_);
      }
      progress_.showJob(job);
   }
   
   @Override
   public void setInitialJobs(List<Job> jobs)
   {
      list_.setInitialJobs(jobs);
   }
   
   @Override
   public void addJob(Job job)
   {
      list_.addJob(job, null);
   }
   
   @Override
   public void insertJob(Job job)
   {
      list_.insertJob(job, null);
   }
   
   @Override
   public void removeJob(Job job)
   {
      list_.removeJob(job, null);
   }
   
   @Override
   public void updateJob(Job job)
   {
      list_.updateJob(job);
   }
   
   @Override
   public void clear()
   {
      list_.clear();
   }
   
   @Override
   public void syncElapsedTime(int timestamp)
   {
      list_.syncElapsedTime(timestamp);
   }

   @Override
   public Toolbar getToolbar()
   {
      return toolbar_;
   }
   
   @Override
   public JobOutputPanel getOutputPanel()
   {
      return output_;
   }
   
   @Override
   public SlidingLayoutPanel getPanel()
   {
      return panel_;
   }

   @Handler
   public void onSortLauncherJobsRecorded()
   {
      sortMenu_.setCurrentSort(UIPrefsAccessor.JOBS_SORT_RECORDED);
      sortButton_.setText(sortMenu_.getCurrentSortName());
      list_.resort();
   }
   
   @Handler
   public void onSortLauncherJobsState()
   {
      sortMenu_.setCurrentSort(UIPrefsAccessor.JOBS_SORT_STATE);
      sortButton_.setText(sortMenu_.getCurrentSortName());
      list_.resort();
   }

   @Handler
   public void onRefreshLauncherJobsList()
   {
      list_.resort();
   }
   
   // widgets
   private JobOutputPanel output_;
   private SlidingLayoutPanel panel_;
   private final Toolbar toolbar_;
   private final ToolbarButton allJobs_;
   private JobProgress progress_;
   private ToolbarButton sortButton_;
   
   // internal state
   private String current_;
   
   // injected
   private final Commands commands_;
   private final EventBus events_;
   private final LauncherJobsList list_;
   private final LauncherJobSortMenu sortMenu_;
}
