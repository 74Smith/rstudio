/*
 * LauncherJobSortMenu.java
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
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.inject.Inject;
import com.google.inject.Provider;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;

public class LauncherJobSortMenu extends ToolbarPopupMenu
{
   @Inject
   public LauncherJobSortMenu(Provider<Commands> pCommands,
                              LauncherJobsList.SortOrder sortOrder)
   {
      pCommands_ = pCommands;
      sortOrder_ = sortOrder;
      
      addItem(pCommands_.get().sortWorkbenchJobsRecorded().createMenuItem(false));
      addItem(pCommands_.get().sortWorkbenchJobsState().createMenuItem(false));
      updateCheckedCommand();
   }
   
   /**
    * @return UserPrefs.JOBS_SORT_RECORDED or JOBS_SORT_STATE
    */
   public String getCurrentSort()
   {
      return sortOrder_.getSortOrder();
   }
   
   public void setCurrentSort(String sort)
   {
      if (sort != UserPrefs.LAUNCHER_JOBS_SORT_RECORDED && 
          sort != UserPrefs.LAUNCHER_JOBS_SORT_STATE)
      {
         sort = UserPrefs.LAUNCHER_JOBS_SORT_RECORDED;
      }
      
      sortOrder_.setSortOrder(sort); 
      updateCheckedCommand();
   }
  
   public String getCurrentSortName()
   {
      switch (getCurrentSort())
      {
         case UserPrefs.LAUNCHER_JOBS_SORT_RECORDED:
         default:
            return "Sorted by submission time";
            
         case UserPrefs.LAUNCHER_JOBS_SORT_STATE:
            return "Sorted by job state";
      }
   }

   private void updateCheckedCommand()
   {
      switch (getCurrentSort())
      {
         case UserPrefs.LAUNCHER_JOBS_SORT_RECORDED:
         default:
            pCommands_.get().sortWorkbenchJobsRecorded().setChecked(true);
            pCommands_.get().sortWorkbenchJobsState().setChecked(false);
            break;

         case UserPrefs.LAUNCHER_JOBS_SORT_STATE:
            pCommands_.get().sortWorkbenchJobsRecorded().setChecked(false);
            pCommands_.get().sortWorkbenchJobsState().setChecked(true);
            break;
      }
   }

   // injected
   private final Provider<Commands> pCommands_;
   private final LauncherJobsList.SortOrder sortOrder_;
}
