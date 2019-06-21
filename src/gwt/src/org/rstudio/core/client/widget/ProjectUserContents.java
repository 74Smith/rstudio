/*
 * ProjectUserContents.java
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
package org.rstudio.core.client.widget;

import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.common.filetypes.FileIcon;
import org.rstudio.studio.client.common.filetypes.events.OpenSourceFileEvent;
import org.rstudio.studio.client.projects.events.FollowProjectUserEvent;
import org.rstudio.studio.client.projects.events.SyncProjectUserCursorEvent;
import org.rstudio.studio.client.projects.model.ProjectUser;

import com.google.gwt.core.client.GWT;
import com.google.gwt.dom.client.Style.Cursor;
import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import com.google.gwt.event.logical.shared.ValueChangeEvent;
import com.google.gwt.event.logical.shared.ValueChangeHandler;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.ui.CheckBox;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.HorizontalPanel;
import com.google.gwt.user.client.ui.Image;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.Widget;

public class ProjectUserContents extends Composite
{

   private static ProjectUserContentsUiBinder uiBinder = GWT
         .create(ProjectUserContentsUiBinder.class);

   interface ProjectUserContentsUiBinder extends
         UiBinder<Widget, ProjectUserContents>
   {
   }

   public ProjectUserContents(final ProjectUser user, boolean following, 
         boolean followed, final Command onDismissed)
   {
      initWidget(uiBinder.createAndBindUi(this));
      userNameLabel_.setText(user.getUsername());
      
      final String lastSeen = StringUtil.formatElapsedTime(
            user.getTimeSinceLastSeen()) + " ago";

      // show following UI if appropriate
      if (followed) 
      {
         followedLabel_.getElement().getStyle().setBackgroundColor(
               user.getColor());
         followedLabel_.setVisible(true);
      }
      // hint that the file name is clickable
      fileLink_.getElement().getStyle().setCursor(Cursor.POINTER);

      if (!StringUtil.isNullOrEmpty(user.getCurrentlyEditing()))
      {
        ClickHandler goToFile = new ClickHandler()
        {
            @Override
            public void onClick(ClickEvent arg0)
            {
               onDismissed.execute();
               jumpToFile(user.getCurrentlyEditing());
               syncProjectUserCursor(user, user.getCurrentlyEditing());
            }
         };
         FileSystemItem activeFile = FileSystemItem.createFile(
               user.getCurrentlyEditing());
         FileIcon fileIcon = RStudioGinjector.INSTANCE.getFileTypeRegistry().getIconForFile(activeFile);
         fileTypeIcon_.setResource(fileIcon.getImageResource());
         fileTypeIcon_.setAltText(fileIcon.getDescription());
         fileLink_.setText(activeFile.getName());
         fileLink_.setTitle(activeFile.getName());
         fileLink_.addClickHandler(goToFile);
         editingLabel_.setText("Editing (" + lastSeen + ")");
      }
      else
      {
         filePanel_.setVisible(false);
         editingLabel_.setText("Last seen " + lastSeen);
      }

      followCheck_.setValue(following);
      followCheck_.addValueChangeHandler(new ValueChangeHandler<Boolean>()
      {
         @Override
         public void onValueChange(ValueChangeEvent<Boolean> event)
         {
            onDismissed.execute();
            // begin following this user
            RStudioGinjector.INSTANCE.getEventBus().fireEvent(
                  new FollowProjectUserEvent(
                        event.getValue() ? user: null));

            // jump to whichever file they have open (if they have any file open
            // at all)
            if (event.getValue() && 
                !StringUtil.isNullOrEmpty(user.getCurrentlyEditing()))
               jumpToFile(user.getCurrentlyEditing());
         }
      });
   }
   
   private void jumpToFile(String path)
   {
      FileSystemItem file = FileSystemItem.createFile(path);
      RStudioGinjector.INSTANCE.getEventBus().fireEvent(
            new OpenSourceFileEvent(file, 
                  RStudioGinjector.INSTANCE.getFileTypeRegistry()
                                           .getTextTypeForFile(file)));
   }
   
   private void syncProjectUserCursor(ProjectUser user, String path)
   {
      RStudioGinjector.INSTANCE.getEventBus().fireEvent(
            new SyncProjectUserCursorEvent(user, path));
   }
   
   @UiField Label userNameLabel_;
   @UiField Label editingLabel_;
   @UiField Label followedLabel_;
   @UiField HyperlinkLabel fileLink_;
   @UiField HorizontalPanel filePanel_;
   @UiField Image fileTypeIcon_;
   @UiField CheckBox followCheck_;
}
