/*
 * ProjectUserList.java
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
package org.rstudio.studio.client.application.ui;

import java.util.HashMap;

import org.rstudio.core.client.theme.res.ThemeStyles;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.projects.events.FollowProjectUserEvent;
import org.rstudio.studio.client.projects.events.FollowUserEvent;
import org.rstudio.studio.client.projects.events.ProjectUserChangedEvent;
import org.rstudio.studio.client.projects.model.ProjectUser;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;

import com.google.gwt.core.client.JsArray;
import com.google.gwt.dom.client.Style;
import com.google.gwt.event.logical.shared.ResizeEvent;
import com.google.gwt.event.logical.shared.ResizeHandler;
import com.google.gwt.user.client.Window;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.FlowPanel;
import com.google.gwt.user.client.ui.HorizontalPanel;
import com.google.gwt.user.client.ui.Label;

public class ProjectUserList extends Composite
{
   public ProjectUserList(final ProjectsServerOperations server)
   {
      HorizontalPanel outerPanel = new HorizontalPanel();
      outerPanel.setWidth("100%");

      // initialize our root widget
      panel_ = new FlowPanel();
      panel_.setWidth("100%");
      outerPanel.add(panel_);
      outerPanel.setCellWidth(panel_, "100%");

      // register for add/remove events
      EventBus events = RStudioGinjector.INSTANCE.getEventBus();
      events.addHandler(ProjectUserChangedEvent.TYPE, 
            new ProjectUserChangedEvent.Handler()
      {
         @Override
         public void onProjectUserChanged(ProjectUserChangedEvent event)
         {
            JsArray<ProjectUser> users = event.getUsers();

            // if replacing the whole list, clear it out
            if (event.getChangeType() == ProjectUserChangedEvent.REPLACED)
            {
               userWidgets_.clear();
               panel_.clear();
            }

            // process each user received from the server
            for (int i = 0; i < users.length(); i++)
            {
               ProjectUser user = users.get(i);
               String sessionId = user.getSessionId();
               if (event.getChangeType() == ProjectUserChangedEvent.JOINED ||
                   event.getChangeType() == ProjectUserChangedEvent.REPLACED)
               {
                  if (!userWidgets_.containsKey(sessionId))
                  {
                     ProjectUserWidget userWidget = 
                           new ProjectUserWidget(server, user);

                     // if we're following this user, decorate their icon
                     if (followingUser_ != null &&
                         followingUser_.getSessionId() == sessionId)
                     {
                        userWidget.setFollowing(true);
                     }

                     userWidgets_.put(sessionId, userWidget);
                  }
               }
               else if (event.getChangeType() == ProjectUserChangedEvent.LEFT)
               {
                  if (userWidgets_.containsKey(sessionId))
                  {
                     userWidgets_.remove(sessionId);
                  }
               }
               
               // if the session we were following is no longer in the list of
               // sessions, clean it up
               if (followingUser_ != null && 
                   !userWidgets_.containsKey(followingUser_.getSessionId()))
               {
                  followingUser_ = null;
               }
            }
            
            // redraw with new users
            redraw();
         }
      });
      
      // decorate widgets when following a user
      events.addHandler(FollowProjectUserEvent.TYPE, 
            new FollowProjectUserEvent.Handler()
      {
         @Override
         public void onFollowProjectUser(FollowProjectUserEvent event)
         {
            followingUser_ = event.getUser();
            for (String sessionId: userWidgets_.keySet())
            {
               userWidgets_.get(sessionId).setFollowing(
                     event.getUser() != null &&
                     event.getUser().getSessionId() == sessionId);
            }
         }
      });
      
      events.addHandler(FollowUserEvent.TYPE, new FollowUserEvent.Handler()
      {
         @Override
         public void onFollowUser(FollowUserEvent event)
         {
            String sessionId = event.getUser().getSessionId();
            if (userWidgets_.containsKey(sessionId)) 
            {
               userWidgets_.get(sessionId).showFollowedNotification(
                     event.getUser(), event.following());
            }
         }
      });
      
      // it'd be preferable to use the RequiresResize/ProvidesResize pattern
      // here, but in this case our size can only change when the window's does,
      // and there are a number of parent widgets in the chain that don't
      // ProvidesResize
      Window.addResizeHandler(new ResizeHandler()
      {
         @Override
         public void onResize(ResizeEvent event)
         {
            redraw();
         }
      });

      // we can't set margin/padding directly on the inner panel because its 
      // content is floated
      panel_.getElement().getParentElement().getStyle().setPaddingRight(10, 
            Style.Unit.PX);

      initWidget(outerPanel);
   }
   
   private void redraw()
   {
      panel_.clear();

      int userWidth = 26;

      // too small to draw anything
      if (panel_.getElement().getClientWidth() < userWidth)
         return;
      
      // draw as many users as we can
      int currentWidth = 0;
      int maxWidth = panel_.getElement().getClientWidth();
      int numUsers = 0;
      for (String userSession: userWidgets_.keySet())
      {
         // if there isn't space for at least two more users, but we have at 
         // least two more, draw an overflow indicator for the last one
         if (currentWidth + (userWidth * 2) > maxWidth &&
             (numUsers + 1) < userWidgets_.size())
         {
            // we're about to overflow; just add a label indicating the number
            // of remaining users 
            Label overflow = new Label("+" + (userWidgets_.size() - numUsers));
            overflow.addStyleName(
                  ProjectUserWidget.RESOURCES.style().projectUserHost());
            overflow.addStyleName(
                  ProjectUserWidget.RESOURCES.style().projectUser());
            overflow.addStyleName(
                  ProjectUserWidget.RESOURCES.style().projectUserOverflow());
            overflow.addStyleName(
                  ThemeStyles.INSTANCE.toolbarButtonInfoLabel());
            panel_.insert(overflow, 0);
            break;
         }
         // add this user to the list
         numUsers++;
         panel_.add(userWidgets_.get(userSession));
         currentWidth += userWidth;
      }
   }

   HashMap<String, ProjectUserWidget> userWidgets_ = 
         new HashMap<String, ProjectUserWidget>();
   private FlowPanel panel_;
   private ProjectUser followingUser_;
}
