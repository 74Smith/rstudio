/*
 * WebApplicationHeaderOverlay.java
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

import org.rstudio.core.client.BrowseCap;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.command.AppMenuBar;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.SessionCountChangedEvent;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.application.ui.ProjectUserList;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.model.SessionInfo;

import com.google.gwt.dom.client.Style;
import com.google.gwt.dom.client.Style.Unit;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.ui.MenuItem;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;
import com.google.inject.Provider;

public class WebApplicationHeaderOverlay
{
   public interface Context
   {
      void addCommand(Widget widget);
      Widget addCommandSeparator();
      void addRightCommand(Widget widget);
      Widget addRightCommandSeparator();
      void addProjectCommand(Widget widget);
      Widget addProjectCommandSeparator();
      void addProjectRightCommand(Widget widget);
      Widget addProjectRightCommandSeparator();
      AppMenuBar getMainMenu();
   }
   
   public WebApplicationHeaderOverlay()
   {  
      RStudioGinjector.INSTANCE.injectMembers(this);
   }
   
   @Inject
   public void initialize(Commands commands,
                          ApplicationServerOperations server,
                          GlobalDisplay globalDisplay,
                          Provider<Session> pSession,
                          EventBus eventBus)
   {
      commands_ = commands;
      server_ = server;
      globalDisplay_ = globalDisplay;
      pSession_ = pSession;
      eventBus_ = eventBus;
      userList_ = new ProjectUserList();
   }
   
   public void addCommands(Context context)
   {
      if (isMultiSession())
      {
         sessionsMenu_ = new SessionsPopupMenu(server_, 
                                               globalDisplay_,
                                               commands_); 
         sessionsButton_ = new ToolbarButton("Sessions", 
                                             (ImageResource)null,
                                             sessionsMenu_,
                                             true);
         Style style = sessionsButton_.getElement().getStyle();
         if (BrowseCap.isFirefox())
         {
            style.setMarginTop(-3, Unit.PX);
            style.setMarginRight(3, Unit.PX);
         }
         else
         {
            style.setMarginTop(-1, Unit.PX);
            style.setMarginRight(7, Unit.PX);
         }
         context.addCommand(sessionsButton_);
             
         SessionInfo sessionInfo = pSession_.get().getSessionInfo();
         setSessionCount(sessionInfo.getActiveSessionCount());
         eventBus_.addHandler(SessionCountChangedEvent.TYPE, new SessionCountChangedEvent.Handler()
         {
            @Override
            public void onSessionCountChanged(SessionCountChangedEvent event)
            {
               setSessionCount(event.getCount());
            }
         });
         
         
         commands_.newSession().setDesc(
               sessionsMenu_.getNewSessionTooltip(isProject()));
        
         
         context.addCommand(commands_.newSession().createToolbarButton());
         context.addCommandSeparator();
         
         // R versions
         if (sessionInfo.getMultiVersion())
         {
            VersionsPopupMenu versionsPopupMenu = 
                          new VersionsPopupMenu(sessionInfo, eventBus_);
         
            context.addProjectRightCommandSeparator();
            context.addProjectRightCommand(
                              versionsPopupMenu.createToolbarButton());
            
            altVersionsSeparator_ = context.addRightCommandSeparator();
            VersionsPopupMenu altVersionsPopupMenu = 
                          new VersionsPopupMenu(sessionInfo, eventBus_);
            altVersionsMenuButton_ = altVersionsPopupMenu.createToolbarButton();
            Style btnStyle = altVersionsMenuButton_.getElement().getStyle();
            if (BrowseCap.isFirefox())
               btnStyle.setMarginTop(1, Unit.PX);
            else
               btnStyle.setMarginTop(2, Unit.PX);
            context.addRightCommand(altVersionsMenuButton_);
         }
      }
      
      context.addProjectCommand(userList_);
   }
   
   public void setGlobalToolbarVisible(Context context, boolean visible)
   {
      // show/hide versions menu
      if (pSession_.get().getSessionInfo().getMultiVersion())
      {
         altVersionsSeparator_.setVisible(!visible);
         altVersionsMenuButton_.setVisible(!visible);
      }
         
      // trim the main menu if we've added a bunch of other stuff to 
      // the right side 
      for (MenuItem menuItem : context.getMainMenu().getItems())
      {
         String text = menuItem.getText();
         if (text.equals("Plots") || text.equals("Build"))
            menuItem.setVisible(visible);
      }
   }
   
   private boolean isProject()
   {
      return pSession_.get().getSessionInfo().getActiveProjectFile() != null;
   }
   
   private boolean isMultiSession()
   {
      return pSession_.get().getSessionInfo().getMultiSession();
   }
   
   private void setSessionCount(int count)
   {
      if (count > 1)
         sessionsButton_.setInfoText("(" + count + ")");
      else
         sessionsButton_.setInfoText(null);
   }
   
   private Commands commands_;
   
   private ApplicationServerOperations server_;
   private GlobalDisplay globalDisplay_;
   private EventBus eventBus_;
   private Provider<Session> pSession_;
   private ProjectUserList userList_;
   private Widget altVersionsSeparator_;
   private ToolbarButton altVersionsMenuButton_;
   
   private ToolbarButton sessionsButton_;
   private SessionsPopupMenu sessionsMenu_;
   
}
