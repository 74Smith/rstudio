/*
 * SharedProjectList.java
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
package org.rstudio.studio.client.projects.ui;

import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.WidgetListBox;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.projects.model.SharedProjectDetails;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;

import com.google.gwt.core.client.JsArray;

public class SharedProjectList extends WidgetListBox<SharedProjectEntry>
{
   public SharedProjectList(ProjectsServerOperations server)
   {
      server_ = server;
   }

   public void populate()
   {
      if (populated_ || populating_)
         return;
      
      populating_ = true;
      server_.getSharedProjects(
            new ServerRequestCallback<JsArray<SharedProjectDetails>>()
      {
         @Override
         public void onResponseReceived(JsArray<SharedProjectDetails> projects)
         {
            populating_ = false;
            populated_ = true;
            for (int i = 0; i < projects.length(); i++)
            {
               SharedProjectEntry entry = new SharedProjectEntry();
               FileSystemItem dir = FileSystemItem.createDir(
                     projects.get(i).getProjectDir());
               entry.setProjectName(dir.getName());
               entry.setProjectOwner(projects.get(i).getProjectOwner());
               addItem(entry);
            }
         }
         
         @Override
         public void onError(ServerError error)
         {
            populating_ = false;
            setEmptyText("Could not load the list of shared projects: " + 
               error.getMessage());
         }
      });
   }
   
   private boolean populated_ = false;
   private boolean populating_ = false;
   private final ProjectsServerOperations server_;
}
