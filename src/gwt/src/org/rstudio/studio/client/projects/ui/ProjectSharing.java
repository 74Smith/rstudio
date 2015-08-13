/*
 * ProjectSharing.java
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

import org.rstudio.core.client.widget.ThemedButton;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.event.dom.client.ChangeEvent;
import com.google.gwt.event.dom.client.ChangeHandler;
import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.ListBox;
import com.google.gwt.user.client.ui.TextBox;
import com.google.gwt.user.client.ui.Widget;

public class ProjectSharing extends Composite
{

   private static ProjectSharingUiBinder uiBinder = GWT
         .create(ProjectSharingUiBinder.class);

   interface ProjectSharingUiBinder extends UiBinder<Widget, ProjectSharing>
   {
   }

   public ProjectSharing(JsArrayString initialUserList)
   {
      initWidget(uiBinder.createAndBindUi(this));
      
      if (initialUserList != null)
      {
         for (int i = 0; i < initialUserList.length(); i++)
         {
            sharedUsersList_.addItem(initialUserList.get(i));
         }
      }
      
      addUserButton_.addClickHandler(new ClickHandler()
      {
         @Override
         public void onClick(ClickEvent event)
         {
            sharedUsersList_.addItem(newUserText_.getText());
         }
      });
      
      removeUserButton_.addClickHandler(new ClickHandler()
      {
         @Override
         public void onClick(ClickEvent event)
         {
            if (sharedUsersList_.getSelectedIndex() >= 0)
               sharedUsersList_.removeItem(sharedUsersList_.getSelectedIndex());
         }
      });
      
      sharedUsersList_.addChangeHandler(new ChangeHandler()
      {
         @Override
         public void onChange(ChangeEvent event)
         {
            removeUserButton_.setEnabled(sharedUsersList_.getItemCount() > 0);
         }
      });
      
      removeUserButton_.setEnabled(false);
   }
   
   public JsArrayString getSharedUsers()
   {
      JsArrayString users = JsArrayString.createArray().cast();
      for (int i = 0; i < sharedUsersList_.getItemCount(); i++)
      {
         users.push(sharedUsersList_.getItemText(i));
      }
      return users;
   }
   
   @UiField ListBox sharedUsersList_;
   @UiField TextBox newUserText_;
   @UiField ThemedButton addUserButton_;
   @UiField ThemedButton removeUserButton_;
}
