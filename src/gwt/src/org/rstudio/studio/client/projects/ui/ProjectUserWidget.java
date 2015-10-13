/*
 * ProjectUserWidget.java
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

import org.rstudio.studio.client.projects.model.ProjectUserRole;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.Widget;

public class ProjectUserWidget extends Composite
{

   private static ProjectUserWidgetUiBinder uiBinder = GWT
         .create(ProjectUserWidgetUiBinder.class);

   interface ProjectUserWidgetUiBinder extends
         UiBinder<Widget, ProjectUserWidget>
   {
   }
   
   public ProjectUserWidget(ProjectUserRole userRole)
   {
      this();
      applyUserRole(userRole);
   }

   public ProjectUserWidget()
   {
      initWidget(uiBinder.createAndBindUi(this));
   }
   
   public ProjectUserRole getUserRole()
   {
      return userRole_;
   }
   
   public void setUsername(String username)
   {
      ProjectUserRole userRole = ProjectUserRole.create(username, 
            ProjectUserRole.ROLE_COLLABORATOR);
      applyUserRole(userRole);
   }
   
   private void applyUserRole(ProjectUserRole userRole)
   {
      usernameLabel_.setText(userRole.getUsername());
      if (userRole.getRole() == ProjectUserRole.ROLE_OWNER) 
      {
         roleLabel_.setText("(owner)");
      }
      userRole_ = userRole;
   }

   private ProjectUserRole userRole_;
   @UiField Label usernameLabel_;
   @UiField Label roleLabel_;
}
