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

import org.rstudio.core.client.events.HasSelectionCommitHandlers;
import org.rstudio.core.client.events.SelectionCommitEvent;
import org.rstudio.core.client.events.SelectionCommitHandler;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.ProgressIndicator;
import org.rstudio.core.client.widget.WidgetListBox;
import org.rstudio.studio.client.common.HelpLink;
import org.rstudio.studio.client.common.ProgressDelayer;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.projects.model.SharedProjectDetails;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.event.shared.HandlerRegistration;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Widget;

public class SharedProjectList extends Composite
                      implements HasSelectionCommitHandlers<FileSystemItem>
{
   private static SharedProjectListUiBinder uiBinder = GWT
         .create(SharedProjectListUiBinder.class);

   interface SharedProjectListUiBinder extends
         UiBinder<Widget, SharedProjectList>
   {
   }

   public SharedProjectList(ProjectsServerOperations server,
         ProgressIndicator indicator)
   {
      server_ = server;
      indicator_ = indicator;
      projectList_ = new WidgetListBox<SharedProjectEntry>();
      projectList_.addSelectionCommitHandler(
            new SelectionCommitHandler<SharedProjectEntry>()
      {
         @Override
         public void onSelectionCommit(
               SelectionCommitEvent<SharedProjectEntry> event)
         {
            // extract project details from selection commit event
            SharedProjectEntry entry = event.getSelectedItem();
            if (entry == null)
               return;
            SharedProjectDetails projectDetails = entry.getProjectDetails();
            if (projectDetails == null)
               return;

            // fire commit event with project file
            SelectionCommitEvent.fire(SharedProjectList.this, 
                  FileSystemItem.createFile(projectDetails.getProjectFile()));
         }
      });
      initWidget(uiBinder.createAndBindUi(this));
      setHeight("100%");
      setWidth("100%");
      helpLink_.setLink("project_sharing");
      helpLink_.setCaption("Project Sharing");
      helpLink_.setWithVersionInfo(true);
   }

   public void populate()
   {
      if (populated_ || populating_)
         return;
      
      populating_ = true;
      final ProgressDelayer progress = new ProgressDelayer(
            indicator_, 250, "Finding projects...");
      server_.getSharedProjects(0,
            new ServerRequestCallback<JsArray<SharedProjectDetails>>()
      {
         @Override
         public void onResponseReceived(JsArray<SharedProjectDetails> projects)
         {
            populating_ = false;
            populated_ = true;
            if (projects.length() == 0)
            {
               projectList_.setEmptyText("No projects are currently shared " +
                     "with you.");
            }
            else
            {
               for (int i = 0; i < projects.length(); i++)
               {
                  SharedProjectEntry entry = new SharedProjectEntry(
                        projects.get(i));
                  projectList_.addItem(entry);
               }
            }
            progress.dismiss();
         }
         
         @Override
         public void onError(ServerError error)
         {
            populating_ = false;
            projectList_.setEmptyText(
                  "Could not load the list of shared projects: " + 
               error.getMessage());
            progress.dismiss();
         }
      });
   }
   
   public FileSystemItem getSelectedItem()
   {
      SharedProjectEntry entry = projectList_.getSelectedItem();
      if (entry != null)
      {
         return FileSystemItem.createFile(
               entry.getProjectDetails().getProjectFile());
      }
      return null;
   }
   
   @Override
   public HandlerRegistration addSelectionCommitHandler(
         SelectionCommitHandler<FileSystemItem> handler)
   {
      return addHandler(handler, SelectionCommitEvent.getType());
   }

   @UiField(provided=true) WidgetListBox<SharedProjectEntry> projectList_;
   @UiField HelpLink helpLink_;
   
   private boolean populated_ = false;
   private boolean populating_ = false;
   private final ProjectsServerOperations server_;
   private final ProgressIndicator indicator_;
}
