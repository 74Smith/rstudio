/*
 * LauncherJobsPaneWidgets.java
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

import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.core.client.theme.res.ThemeStyles;
import org.rstudio.core.client.widget.SlidingLayoutPanel;
import org.rstudio.core.client.widget.Toolbar;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.core.client.widget.UIPrefMenuItem;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.icons.StandardIcons;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UIPrefs;
import org.rstudio.studio.client.workbench.views.jobs.events.JobSelectionEvent;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;
import org.rstudio.studio.client.workbench.views.jobs.model.JobConstants;

import javax.annotation.Nullable;

public class LauncherJobsPaneWidgets implements JobsPaneOperations
{
   public LauncherJobsPaneWidgets()
   {
      RStudioGinjector.INSTANCE.injectMembers(this);
      
      toolbar_ = new Toolbar();
      
      allJobs_ = new ToolbarButton(
            commands_.helpBack().getImageResource(), evt ->
      {
         // deselect current job
         events_.fireEvent(new JobSelectionEvent(current_,
               JobConstants.JOB_TYPE_LAUNCHER, false, true));
      });
      
      allJobs_.setTitle("View all jobs");
      installMainToolbar();
   }
   
   @Inject
   private void initialize(Commands commands,
                           UIPrefs uiPrefs,
                           EventBus events)
   {
      commands_ = commands;
      uiPrefs_ = uiPrefs;
      events_ = events;
   }
   
   @Override
   public Widget createMainWidget()
   {
      list_ = new LauncherJobsList();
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
      toolbar_.addLeftWidget(commands_.startJob().createToolbarButton());
      toolbar_.addLeftSeparator();
      
      // More
      StandardIcons icons = StandardIcons.INSTANCE;
      ToolbarPopupMenu moreMenu = new ToolbarPopupMenu();
      moreMenu.addItem(new UIPrefMenuItem<>(
            uiPrefs_.hideCompletedJobs(), true, "Hide Previously Completed Jobs", uiPrefs_));
      
      ToolbarButton moreButton = new ToolbarButton("More",
            new ImageResource2x(icons.more_actions2x()),
            moreMenu);
   
      toolbar_.addLeftWidget(moreButton);
      
      toolbar_.addLeftSeparator();
      paneStatus_ = new Label();
      paneStatus_.setStyleName(ThemeStyles.INSTANCE.subtitle());
      toolbar_.addLeftWidget(paneStatus_);
      refreshPaneStatusMessage();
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
   public @Nullable String getCurrent()
   {
      return current_;
   }
   
   @Override
   public void setCurrent(@Nullable String current)
   {
      current_ = current;
   }
   
   @Override
   public boolean isCurrent(String id)
   {
      return (current_ != null || id == current_);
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
   
   public void refreshPaneStatusMessage()
   {
      paneStatus_.setText(uiPrefs_.hideCompletedJobs().getValue() ?
            "(previously completed jobs hidden)" : "");
   }
   
   // widgets
   private JobOutputPanel output_;
   private LauncherJobsList list_;
   private SlidingLayoutPanel panel_;
   private final Toolbar toolbar_;
   private final ToolbarButton allJobs_;
   private Label paneStatus_;
   private JobProgress progress_;
   
   // internal state
   private @Nullable String current_;
   
   // injected
   private Commands commands_;
   private EventBus events_;
   private UIPrefs uiPrefs_;
}
