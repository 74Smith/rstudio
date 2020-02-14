/*
 * LauncherJobsList.java
 *
 * Copyright (C) 2009-19 by RStudio, PBC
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

import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

import com.google.inject.Inject;
import org.rstudio.core.client.DebouncedCommand;
import org.rstudio.core.client.SessionServer;
import org.rstudio.core.client.widget.HyperlinkLabel;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.ScrollPanel;
import com.google.gwt.user.client.ui.VerticalPanel;
import com.google.gwt.user.client.ui.Widget;
import org.rstudio.studio.client.workbench.views.jobs.model.JobConstants;
import org.rstudio.studio.client.workbench.views.jobs.model.LauncherJobManager;

public class LauncherJobsList extends Composite
                              implements JobsListView
{
   private static LauncherJobsListUiBinder uiBinder = GWT.create(LauncherJobsListUiBinder.class);
   
   interface LauncherJobsListUiBinder extends UiBinder<Widget, LauncherJobsList> {}
   
   public interface SortOrder
   {
      String getSortOrder();
      void setSortOrder(String sortOrder);
   }

   @Inject
   public LauncherJobsList(SortOrder sortOrder,
                           LauncherJobManager launcherJobManager,
                           LauncherJobItemFactory jobItemFactory)
   {
      sortOrder_ = sortOrder;
      launcherJobManager_ = launcherJobManager;
      jobItemFactory_ = jobItemFactory;

      // limit how often we resort after an item updates; we can receive
      // a burst of "adds" followed by a burst of "updates" on initial display
      resortTimer_ = new DebouncedCommand(200)
      {
         @Override
         protected void execute()
         {
            resort();
         }
      };

      initWidget(uiBinder.createAndBindUi(this));
   
      listImpl_ = new JobsListViewImpl(list_);
 
      updateVisibility();
   }
   
   @Override
   protected void onUnload()
   {
      launcherJobManager_.stopTrackingAllJobStatuses();
      super.onUnload();
   }
   
   @Override
   public boolean addJob(Job job)
   {
      if (listImpl_.hasJob(job.id))
         return false;
      
      listImpl_.addJob(jobItemFactory_.create(job));
      updateVisibility();
      return true;
   }
   
   @Override
   public boolean insertJob(Job insertedJob)
   {
      if (listImpl_.hasJob(insertedJob.id))
         return false;
   
      switch (sortOrder_.getSortOrder())
      {
         default:
         case UserPrefs.LAUNCHER_JOBS_SORT_RECORDED:
            // list implementation inserts based on "recorded"
            listImpl_.insertJob(jobItemFactory_.create(insertedJob));
            break;
            
         case UserPrefs.LAUNCHER_JOBS_SORT_STATE:
            // keep list sorted by most recently recorded jobs first within their state group;
            // states are sorted based on order determined by remapState()
            int insertedJobGroup = remapState(insertedJob.state);
            int insertPosition = 0;
            for (int i = 0; i < list_.getWidgetCount(); i++)
            {
               insertPosition = i;
               Job currentJob = ((JobItemView) list_.getWidget(i)).getJob();
               int currentJobGroup = remapState(currentJob.state);
               if (currentJobGroup > insertedJobGroup)
               {
                  // inserted item is first one in its group, insert here
                  insertPosition = i;
                  break;
               }
               
               if (currentJobGroup == insertedJobGroup)
               {
                  // at start of group, insert in this group
                  insertPosition = insertInGroup(i, currentJobGroup, insertedJob.recorded);
                  break;
               }
               insertPosition++;
            }
            listImpl_.insertJobAt(jobItemFactory_.create(insertedJob), insertPosition);
            break;
      }
      updateVisibility();
      return true;
   }

   private int insertInGroup(int groupStart, int jobGroup, int insertedJobRecorded)
   {
      int i;
      for (i = groupStart; i < list_.getWidgetCount(); i++)
      {
         Job currentJob = ((JobItemView) list_.getWidget(i)).getJob();
         int currentJobGroup = remapState(currentJob.state);
         
         // did we reach the end of the group?
         if (currentJobGroup != jobGroup)
            break;
         
         // did we reach an older job?
         if (currentJob.recorded <= insertedJobRecorded)
            break;
      }
      return i;
   }

   @Override
   public boolean removeJob(Job job)
   {
      if (!listImpl_.removeJob(job))
         return false;
      
      updateVisibility();
      return true;
   }
   
   @Override
   public void updateJob(Job job)
   {
      listImpl_.updateJob(job);
      resortTimer_.nudge();
   }
   
   @Override
   public void clear()
   {
      listImpl_.clear();
      updateVisibility();
   }
   
   @Override
   public void syncElapsedTime(int timestamp)
   {
      listImpl_.syncElapsedTime(timestamp);
   }
   
   @Override
   public Job getJob(String id)
   {
      return listImpl_.getJob(id);
   }
   
   @Override
   public int jobCount()
   {
      return listImpl_.jobCount();
   }

   @Override
   public List<Job> getJobs()
   {
      return listImpl_.getJobs();
   }
   
   @Override
   public void setInitialJobs(List<Job> jobs)
   {
       // clear any current state
      clear();
     
      // Sort jobs with current sort (be a good citizen and
      // don't touch the received list).
      List<Job> sortedJobs = new ArrayList<>(jobs);
      
      // always sort by "recorded" first so we're sorted nicely within
      // same "states" below
      sortedJobs.sort(Comparator.comparingInt(j -> j.recorded));
      
      switch (sortOrder_.getSortOrder())
      {
         default:
         case UserPrefs.LAUNCHER_JOBS_SORT_RECORDED:
            // already done!
            break;
            
         case UserPrefs.LAUNCHER_JOBS_SORT_STATE:
            sortedJobs.sort(new SortbyState());
            break;
      }
      
      // add each to the panel
      for (Job job: sortedJobs)
      {
         addJob(job);
      }
   }
   
   public void resort()
   {
      setInitialJobs(listImpl_.getJobs());
   }

   public void reset(SessionServer server)
   {
      // resets the state of this launcher object and its dependencies
      // in preparation for connecting to a different launcher server
      listImpl_.clear();
      launcherJobManager_.reset(server);

      updateVisibility();
   }

   private void updateVisibility()
   {
      scroll_.setVisible(jobCount() > 0);
      empty_.setVisible(jobCount() == 0);
   }
   
   private int remapState(int state)
   {
      // smallest number shows first when sorted by state
      switch (state)
      {
         default:
         case JobConstants.STATE_IDLE:
            return 0;
         case JobConstants.STATE_RUNNING:
            return 1;
         case JobConstants.STATE_SUCCEEDED:
            return 2;
         case JobConstants.STATE_FAILED:
            return 3;
         case JobConstants.STATE_CANCELLED:
            return 4;
      }
   }
     
   private class SortbyState implements Comparator<Job>
   {
      // used to sort by status
      public int compare(Job a, Job b)
      {
         return remapState(b.state) - remapState(a.state);
      }
   }
 
   @UiField VerticalPanel list_;
   @UiField Label empty_;
   @UiField HyperlinkLabel signinLabel_;
   @UiField ScrollPanel scroll_;
   
   private final JobsListViewImpl listImpl_;
   private final DebouncedCommand resortTimer_;

   // Injected ----
   private final SortOrder sortOrder_;
   private final LauncherJobManager launcherJobManager_;
   private final LauncherJobItemFactory jobItemFactory_;
}
