/*
 * SharedProjectEntry.java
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
import org.rstudio.studio.client.projects.model.SharedProjectDetails;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.Widget;

public class SharedProjectEntry extends Composite
{
   private static SharedProjectEntryUiBinder uiBinder = GWT
         .create(SharedProjectEntryUiBinder.class);

   interface SharedProjectEntryUiBinder extends
         UiBinder<Widget, SharedProjectEntry>
   {
   }

   public SharedProjectEntry(SharedProjectDetails details)
   {
      initWidget(uiBinder.createAndBindUi(this));

      details_ = details;
      FileSystemItem projectDir = 
            FileSystemItem.createDir(details.getProjectDir());
      projectName_.setText(projectDir.getName());
      
      // set directory name as tooltip (in case name is truncated due to space)
      projectName_.setTitle(projectDir.getName());

      projectOwner_.setUsername(details.getProjectOwner());
   }
   
   public SharedProjectDetails getProjectDetails()
   {
      return details_;
   }

   private SharedProjectDetails details_;
   @UiField Label projectName_;
   @UiField ProjectUserWidget projectOwner_;
}
