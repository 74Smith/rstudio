/*
 * LauncherJobsSortOrder.java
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

import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;

import com.google.inject.Inject;
import com.google.inject.Provider;

public class LauncherJobsSortOrder implements LauncherJobsList.SortOrder
{
   @Inject
   public LauncherJobsSortOrder(Provider<UserPrefs> pUserPrefs)
   {
      pUserPrefs_ = pUserPrefs; 
   }
   
   @Override
   public String getSortOrder()
   {
      return pUserPrefs_.get().launcherJobsSort().getValue();
   }
   
   @Override
   public void setSortOrder(String sortOrder)
   {
      if (sortOrder != UserPrefs.LAUNCHER_JOBS_SORT_RECORDED && 
          sortOrder != UserPrefs.LAUNCHER_JOBS_SORT_STATE)
      {
         sortOrder = UserPrefs.LAUNCHER_JOBS_SORT_RECORDED;
      }
      
      pUserPrefs_.get().launcherJobsSort().setGlobalValue(sortOrder);
      pUserPrefs_.get().writeUserPrefs();
   }
   
   private final Provider<UserPrefs> pUserPrefs_;
}
