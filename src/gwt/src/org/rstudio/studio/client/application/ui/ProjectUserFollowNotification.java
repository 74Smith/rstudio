/*
 * ProjectUserFollowNotification.java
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

import org.rstudio.studio.client.projects.model.ProjectUser;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.Widget;

public class ProjectUserFollowNotification extends Composite
{

   private static ProjectUserFollowNotificationUiBinder uiBinder = GWT
         .create(ProjectUserFollowNotificationUiBinder.class);

   interface ProjectUserFollowNotificationUiBinder extends
         UiBinder<Widget, ProjectUserFollowNotification>
   {
   }

   public ProjectUserFollowNotification(ProjectUser user, boolean following)
   {
      initWidget(uiBinder.createAndBindUi(this));
      
      userName_.setText(user.getUsername());
      if (following)
      {
         notificationText_.setText("started following your cursor");
      }
      else
      {
         notificationText_.setText("stopped following your cursor");
      }
   }
   
   @UiField Label userName_;
   @UiField Label notificationText_;
}
