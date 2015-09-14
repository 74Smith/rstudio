/*
 * OpenSharedProjectDialog.java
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

import org.rstudio.core.client.theme.DialogTabLayoutPanel;
import org.rstudio.core.client.widget.ModalDialogBase;
import org.rstudio.core.client.widget.ProgressIndicator;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.core.client.events.SelectionCommitEvent;
import org.rstudio.core.client.files.FileSystemContext;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.files.filedialog.FileBrowserWidget;
import org.rstudio.core.client.files.filedialog.FileSystemDialog;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;

import com.google.gwt.event.logical.shared.SelectionEvent;
import com.google.gwt.event.logical.shared.SelectionHandler;
import com.google.gwt.user.client.ui.Widget;

public class OpenSharedProjectDialog extends ModalDialogBase
                                     implements FileBrowserWidget.Host,
                                                FileSystemContext.Callbacks
{
   public OpenSharedProjectDialog(FileSystemContext context, 
         ProjectsServerOperations server,
         ProgressOperationWithInput<FileSystemItem> onCompleted)
   {
      context_ = context;
      context_.setCallbacks(this);
      server_ = server;
      onCompleted_ = onCompleted;
      addCancelButton();
      indicator_ = addProgressIndicator();
      setWidth("525px");
      setHeight("400px");
      setText("Open Project");
   }
   
   // ModalDialogBase implementation ------------------------------------------

   @Override
   protected Widget createMainWidget()
   {
      DialogTabLayoutPanel tabPanel = new DialogTabLayoutPanel();
      browser_ = new FileBrowserWidget(context_, this);
      tabPanel.add(browser_, "My Projects");

      sharedProjects_ = new SharedProjectList(server_);
      tabPanel.add(sharedProjects_, "Shared with Me");

      tabPanel.setWidth("525px");
      tabPanel.setHeight("400px");
      
      tabPanel.addSelectionHandler(new SelectionHandler<Integer>()
      {
         @Override
         public void onSelection(SelectionEvent<Integer> evt)
         {
            // when the second tab is selected, populate the shared project
            // list 
            if (evt.getSelectedItem() == 1)
            {
               sharedProjects_.populate();
            }
         }
      });
      return tabPanel;
   }
   
   // FileBrowserWidget.Host implementation -----------------------------------

   @Override
   public void onSelectionCommit(SelectionCommitEvent<FileSystemItem> event)
   {
      FileSystemItem item = event.getSelectedItem();
      if (item != null && item.isDirectory())
         browser_.cd(item);
      else
         maybeAccept();
   }

   @Override
   public void onSelection(SelectionEvent<FileSystemItem> event)
   {
      browser_.setFilename(event.getSelectedItem().getName());
   }

   @Override
   public String getFilenameLabel()
   {
      return "Project file";
   }

   @Override
   public void onError(String errorMessage)
   {
      RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
            "Project open failed", errorMessage);
   }

   @Override
   public void maybeAccept()
   {
      onCompleted_.execute(browser_.getSelectedItem(), indicator_);
   }

   @Override
   public FileSystemItem[] ls()
   {
      return FileSystemDialog.listFilesWithExtension(context_, ".Rproj");
   }

   // FileSystemContext.Callbacks implementation -----------------------------
   
   @Override
   public void onNavigated()
   {
      browser_.onNavigated();
   }

   @Override
   public void onDirectoryCreated(FileSystemItem directory)
   {
      browser_.onDirectoryCreated(directory);
   }
   
   private FileBrowserWidget browser_;
   private SharedProjectList sharedProjects_;
   private FileSystemContext context_;
   private ProgressIndicator indicator_;
   private ProgressOperationWithInput<FileSystemItem> onCompleted_;

   private final ProjectsServerOperations server_;
}