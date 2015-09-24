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

import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.projects.events.ProjectUserChangedEvent;
import org.rstudio.studio.client.projects.model.ProjectUser;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;

import com.google.gwt.core.client.JsArray;
import com.google.gwt.dom.client.Style.Unit;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.HorizontalPanel;
import com.google.gwt.user.client.ui.Widget;

public class ProjectUserList extends Composite
{
   public ProjectUserList(final ProjectsServerOperations server)
   {
      // initialize our root widget
      panel_ = new HorizontalPanel();
      panel_.getElement().getStyle().setMarginRight(10, Unit.PX);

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
                     Widget userWidget = new ProjectUserWidget(server, user);
                     userWidgets_.put(sessionId, userWidget);
                     panel_.add(userWidget);
                  }
               }
               else if (event.getChangeType() == ProjectUserChangedEvent.LEFT)
               {
                  if (userWidgets_.containsKey(sessionId))
                  {
                     Widget userWidget = userWidgets_.get(sessionId);
                     panel_.remove(userWidget);
                     userWidgets_.remove(sessionId);
                  }
               }
            }
         }
      });
      
      initWidget(panel_);
   }
   
   HashMap<String, Widget> userWidgets_ = new HashMap<String, Widget>();
   private HorizontalPanel panel_;
}
