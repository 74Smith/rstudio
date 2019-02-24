/*
 * LauncherJobsList.java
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

import java.util.function.Consumer;

import com.google.gwt.user.client.Command;
import com.google.inject.Inject;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.workbench.prefs.model.UIPrefs;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.ScrollPanel;
import com.google.gwt.user.client.ui.VerticalPanel;
import com.google.gwt.user.client.ui.Widget;
import org.rstudio.studio.client.workbench.views.jobs.model.LauncherJobManager;

import javax.annotation.Nullable;

public class LauncherJobsList extends Composite
                              implements JobsListView
{
   private static LauncherJobsListUiBinder uiBinder = GWT.create(LauncherJobsListUiBinder.class);

   interface LauncherJobsListUiBinder extends UiBinder<Widget, LauncherJobsList>
   {
   }

   public LauncherJobsList()
   {
      RStudioGinjector.INSTANCE.injectMembers(this);
      
      initWidget(uiBinder.createAndBindUi(this));
   
      baseImpl_ = new JobsListViewImpl(list_);
      
      // register handler for hide completed jobs pref
      uiPrefs_.hideCompletedJobs().addValueChangeHandler(hide ->
      {
         if (list_ == null)
            return;

         for (Widget widget : list_)
         {
            if (widget instanceof JobItem)
            {
               JobItem item = (JobItem) widget;
               if (item.getJob().completed != 0)
               {
                  item.setVisible(!hide.getValue());
               }
            }
         }
      });
 
      updateVisibility();
   }
   
   @Inject
   private void initialize(UIPrefs uiPrefs,
                           LauncherJobManager launcherJobManager)
   {
      uiPrefs_ = uiPrefs;
      launcherJobManager_ = launcherJobManager;
   }
   
   @Override
   protected void onUnload()
   {
      launcherJobManager_.stopTrackingAllJobStatuses();
      super.onUnload();
   }
   
   @Override
   public void addJob(Job job, @Nullable Consumer<JobItem> onAddedItem)
   {
      baseImpl_.addJob(job, (item) -> {
         if (job.completed != 0 && uiPrefs_.hideCompletedJobs().getValue())
            item.setVisible(false);
         updateVisibility();
         
         if (onAddedItem != null)
            onAddedItem.accept(item);
      });
   }
   
   @Override
   public void insertJob(Job job, @Nullable Consumer<JobItem> onInsertedItem)
   {
      baseImpl_.insertJob(job, (item) -> {
         if (job.completed != 0 && uiPrefs_.hideCompletedJobs().getValue())
            item.setVisible(false);
         updateVisibility();
         
         if (onInsertedItem != null)
            onInsertedItem.accept(item);
      });
   }
   
   @Override
   public void removeJob(Job job, @Nullable Command onRemoved)
   {
      baseImpl_.removeJob(job, () -> {
         updateVisibility();
         
         if (onRemoved != null)
            onRemoved.execute();
      });
   }
   
   @Override
   public void updateJob(Job job)
   {
      baseImpl_.updateJob(job);
   }
   
   @Override
   public void clear()
   {
      baseImpl_.clear();
      updateVisibility();
   }
   
   @Override
   public void syncElapsedTime(int timestamp)
   {
      baseImpl_.syncElapsedTime(timestamp);
   }
   
   @Override
   public @Nullable Job getJob(String id)
   {
      return baseImpl_.getJob(id);
   }
   
   @Override
   public int jobCount()
   {
      return baseImpl_.jobCount();
   }
   
   private void updateVisibility()
   {
      scroll_.setVisible(jobCount() > 0);
      empty_.setVisible(jobCount() == 0);
   }

   @UiField VerticalPanel list_;
   @UiField Label empty_;
   @UiField ScrollPanel scroll_;
   
   private final JobsListViewImpl baseImpl_;

   // Injected ----
   UIPrefs uiPrefs_;
   LauncherJobManager launcherJobManager_;
}
