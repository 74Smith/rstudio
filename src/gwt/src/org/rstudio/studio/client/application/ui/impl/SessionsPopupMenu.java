/*
 * SessionsPopupMenu.java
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

import org.rstudio.core.client.widget.ScrollableToolbarPopupMenu;
import org.rstudio.studio.client.application.model.ActiveSession;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.Window;
import com.google.gwt.user.client.ui.MenuItem;

public class SessionsPopupMenu extends ScrollableToolbarPopupMenu
{
   public SessionsPopupMenu(ApplicationServerOperations server,
                            GlobalDisplay globalDisplay)
   {
      super();
      server_ = server;
      globalDisplay_ = globalDisplay;
   }
   
   @Override
   public void getDynamicPopupMenu(final DynamicPopupMenuCallback callback)
   {  
      // clear menu items we have
      clearItems();
      
      // get active sessions
      server_.getActiveSessions(
        GWT.getHostPageBaseURL(),
        new SimpleRequestCallback<JsArray<ActiveSession>>() {
           @Override
           public void onResponseReceived(JsArray<ActiveSession> sessions)
           {
              for (int i = 0; i<sessions.length(); i++)
                 addSessionMenu(sessions.get(i));
              
              callback.onPopupMenu(SessionsPopupMenu.this);
           }
        });
   }

   
   private void addSessionMenu(final ActiveSession session)
   {
      MenuItem menuItem = new MenuItem(session.getWorkingDir(), 
            true, new Command()
      {
         @Override
         public void execute()
         {
            Window.Location.replace(session.getUrl());
         }
      });
      
      addItem(menuItem);
   }
   
   @Override
   protected int getMaxHeight()
   {
      return 500;
   }
   
   interface Resources extends ClientBundle
   {
      ImageResource iconRproject();
      ImageResource iconFolder();
      ImageResource openAllSessions();
      ImageResource openInNewWindow();
   }
   
   @SuppressWarnings("unused")
   private static final Resources RESOURCES =  
                              (Resources) GWT.create(Resources.class);
   
   private ApplicationServerOperations server_;
   
   @SuppressWarnings("unused")
   private GlobalDisplay globalDisplay_;
}
