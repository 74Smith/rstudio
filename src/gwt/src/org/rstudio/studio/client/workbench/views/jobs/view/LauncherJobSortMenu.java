/*
 * LauncherJobSortMenu.java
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

import com.google.inject.Inject;
import com.google.inject.Provider;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UIPrefs;
import org.rstudio.studio.client.workbench.prefs.model.UIPrefsAccessor;

public class LauncherJobSortMenu extends ToolbarPopupMenu
{
   @Inject
   public LauncherJobSortMenu(Provider<Commands> pCommands,
                              Provider<UIPrefs> pUIPrefs)
   {
      pCommands_ = pCommands;
      pUIPrefs_ = pUIPrefs;
      
      addItem(pCommands_.get().sortLauncherJobsRecorded().createMenuItem(false));
      addItem(pCommands_.get().sortLauncherJobsState().createMenuItem(false));
      updateCheckedCommand();
   }
   
   /**
    * @return UIPrefsAccessor.JOBS_SORT_RECORDED or JOBS_SORT_STATE
    */
   public int getCurrentSort()
   {
      return pUIPrefs_.get().launcherJobsSort().getValue();
   }
   
   public void setCurrentSort(int sort)
   {
      if (sort < UIPrefsAccessor.JOBS_SORT_RECORDED || sort > UIPrefsAccessor.JOBS_SORT_STATE)
         sort = UIPrefsAccessor.JOBS_SORT_RECORDED;
      
      pUIPrefs_.get().launcherJobsSort().setGlobalValue(sort);
      pUIPrefs_.get().writeUIPrefs();
      updateCheckedCommand();
   }
  
   public String getCurrentSortName()
   {
      switch (getCurrentSort())
      {
         case UIPrefsAccessor.JOBS_SORT_RECORDED:
         default:
            return "Sorted by submission time";
            
         case UIPrefsAccessor.JOBS_SORT_STATE:
            return "Sorted by job state";
      }
   }

   private void updateCheckedCommand()
   {
      switch (getCurrentSort())
      {
         case UIPrefsAccessor.JOBS_SORT_RECORDED:
         default:
            pCommands_.get().sortLauncherJobsRecorded().setChecked(true);
            pCommands_.get().sortLauncherJobsState().setChecked(false);
            break;

         case UIPrefsAccessor.JOBS_SORT_STATE:
            pCommands_.get().sortLauncherJobsRecorded().setChecked(false);
            pCommands_.get().sortLauncherJobsState().setChecked(true);
            break;
      }
   }

   // injected
   private final Provider<Commands> pCommands_;
   private final Provider<UIPrefs> pUIPrefs_;
}
