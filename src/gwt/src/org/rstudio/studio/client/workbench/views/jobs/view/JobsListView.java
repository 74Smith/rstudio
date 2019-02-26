/*
 * JobsListView.java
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

import com.google.gwt.user.client.Command;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;

import java.util.List;
import java.util.function.Consumer;

public interface JobsListView
{
   void addJob(Job job, Consumer<JobItem> onAddedItem);
   void insertJob(Job job, Consumer<JobItem> onInsertedItem);
   void removeJob(Job job, Command onRemoved);
   void updateJob(Job job);
   void clear();
   void syncElapsedTime(int timestamp);
   Job getJob(String id);
   int jobCount();
   List<Job> getJobs();
   void setInitialJobs(List<Job> jobs);
}
