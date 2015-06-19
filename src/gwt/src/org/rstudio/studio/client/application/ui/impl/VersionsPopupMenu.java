/*
 * VersionsPopupMenu.java
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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
package org.rstudio.studio.client.application.ui.impl;


import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.SwitchToRVersionEvent;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.workbench.model.SessionInfo;

import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.Scheduler;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.ui.MenuItem;



public class VersionsPopupMenu extends ToolbarPopupMenu
{
   public VersionsPopupMenu(SessionInfo sessionInfo, 
                            EventBus eventBus)
   {
      super();
      sessionInfo_ = sessionInfo;
      eventBus_ = eventBus;
    
      JsArray<RVersionSpec> rVersions = sessionInfo.getAvailableRVersions();
      if (rVersions != null)
      {
         for (int i = 0; i<rVersions.length(); i++)
         {
            final RVersionSpec version = rVersions.get(i);
            addItem(new MenuItem("R " + version.getVersion(),
                    new Scheduler.ScheduledCommand()
               {
                  @Override
                  public void execute()
                  {
                     eventBus_.fireEvent(new SwitchToRVersionEvent(version));
                  }
               }));
         }
      }
   }
      
   
   boolean getHasVersions()
   {
      return getItemCount() > 0;
   }
   
   ToolbarButton createToolbarButton()
   {
      return new ToolbarButton("R " + sessionInfo_.getRVersion(),
                               (ImageResource)null,
                               this);
   }
   

   private SessionInfo sessionInfo_;
   private EventBus eventBus_;

}
