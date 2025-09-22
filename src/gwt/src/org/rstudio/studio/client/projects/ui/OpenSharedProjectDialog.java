/*
 * OpenSharedProjectDialog.java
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
package org.rstudio.studio.client.projects.ui;

import com.google.gwt.aria.client.Roles;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.theme.DialogTabLayoutPanel;
import org.rstudio.core.client.widget.ModalDialogBase;
import org.rstudio.core.client.widget.ProgressIndicator;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.core.client.widget.ThemedButton;
import org.rstudio.core.client.events.SelectionCommitEvent;
import org.rstudio.core.client.files.FileSystemContext;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.files.filedialog.FileBrowserWidget;
import org.rstudio.core.client.files.filedialog.FileSystemDialog;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.projects.model.OpenProjectParams;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;

import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import com.google.gwt.event.logical.shared.SelectionEvent;
import com.google.gwt.event.logical.shared.SelectionHandler;
import com.google.gwt.user.client.ui.CheckBox;
import com.google.gwt.user.client.ui.Widget;

public class OpenSharedProjectDialog extends ModalDialogBase
                                     implements FileBrowserWidget.Host,
                                                FileSystemContext.Callbacks
{
   public OpenSharedProjectDialog(FileSystemContext context, 
         ProjectsServerOperations server,
         int defaultType,
         boolean newSessionOption,
         ProgressOperationWithInput<OpenProjectParams> onCompleted)
   {
      super(Roles.getDialogRole());
      context_ = context;
      context_.setCallbacks(this);
      server_ = server;
      onCompleted_ = onCompleted;
      defaultType_ = defaultType;
      ThemedButton okButton = new ThemedButton("Open Project");
      okButton.addClickHandler(new ClickHandler()
      {
         @Override
         public void onClick(ClickEvent arg0)
         {
            maybeAccept();
         }
      });
      addOkButton(okButton);
      addCancelButton();
      
      newSession_ = new CheckBox("Open project in new session");
      if (newSessionOption &&
          RStudioGinjector.INSTANCE.getSession().getSessionInfo()
                                                .getMultiSession())
      {
         addLeftWidget(newSession_);
      }

      indicator_ = addProgressIndicator();
      setWidth("525px");
      setHeight("400px");
      setText("Open Project");
   }
   
   // ModalDialogBase implementation ------------------------------------------

   @Override
   protected Widget createMainWidget()
   {
      tabPanel_ = new DialogTabLayoutPanel("Project Type");
      browser_ = new FileBrowserWidget(context_, this);
      tabPanel_.addWidgetPanel(browser_, "My Projects", ElementIds.SHARED_PROJ_MINE);

      sharedProjects_ = new SharedProjectList(server_, indicator_);
      sharedProjects_.addSelectionCommitHandler(this);
      tabPanel_.addWidgetPanel(sharedProjects_, "Shared with Me", ElementIds.SHARED_PROJ_SHARED);

      tabPanel_.setWidth("525px");
      tabPanel_.setHeight("400px");
      
      tabPanel_.addSelectionHandler(new SelectionHandler<Integer>()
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
      tabPanel_.selectTab(defaultType_);

      return tabPanel_;
   }
   
   // FileBrowserWidget.Host implementation -----------------------------------

   @Override
   public void onSelectionCommit(SelectionCommitEvent<FileSystemItem> event)
   {
      commitFileSystemItem(event.getSelectedItem());
   }

   @Override
   public void onSelection(SelectionEvent<FileSystemItem> event)
   {
      FileSystemItem item = event.getSelectedItem();
      browser_.setFilename(item == null ? "" : item.getName());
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
   public FileSystemItem[] ls()
   {
      return FileSystemDialog.listFilesWithExtension(context_, ".Rproj");
   }

   @Override
   public void maybeAccept()
   {
      if (tabPanel_ != null && tabPanel_.getSelectedIndex() == 0)
         commitFileSystemItem(browser_.getSelectedItem());
      else
         commitProjectFile(sharedProjects_.getSelectedItem());
      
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
   
   // Private methods --------------------------------------------------------
   
   private void commitFileSystemItem(FileSystemItem item)
   {
      if (item != null && tabPanel_.getSelectedIndex() == 0 && 
          item.isDirectory())
         browser_.cd(item);
      else
         commitProjectFile(item);
   }
   
   private void commitProjectFile(FileSystemItem file)
   {
      if (file == null)
      {
         RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
               "No project selected", "Select a project to open, or click " +
               "Cancel to close the dialog.");
      }
      else
      {
         onCompleted_.execute(new OpenProjectParams(file, null, 
               newSession_.getValue()), indicator_);
      }
   }
   
   private DialogTabLayoutPanel tabPanel_;
   private FileBrowserWidget browser_;
   private SharedProjectList sharedProjects_;
   private CheckBox newSession_;
   private int defaultType_;
   
   private FileSystemContext context_;
   private ProgressIndicator indicator_;
   private ProgressOperationWithInput<OpenProjectParams> onCompleted_;

   private final ProjectsServerOperations server_;
}
