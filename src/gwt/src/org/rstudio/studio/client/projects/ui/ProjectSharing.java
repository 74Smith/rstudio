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

import org.rstudio.core.client.JsArrayUtil;
import org.rstudio.core.client.widget.ThemedButton;
import org.rstudio.core.client.widget.WidgetListBox;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.event.dom.client.ChangeEvent;
import com.google.gwt.event.dom.client.ChangeHandler;
import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import com.google.gwt.event.dom.client.KeyPressEvent;
import com.google.gwt.event.dom.client.KeyPressHandler;
import com.google.gwt.event.logical.shared.SelectionEvent;
import com.google.gwt.event.logical.shared.SelectionHandler;
import com.google.gwt.event.logical.shared.ValueChangeEvent;
import com.google.gwt.event.logical.shared.ValueChangeHandler;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.MultiWordSuggestOracle;
import com.google.gwt.user.client.ui.SuggestBox;
import com.google.gwt.user.client.ui.Widget;
import com.google.gwt.user.client.ui.SuggestOracle.Suggestion;

public class ProjectSharing extends Composite
{

   private static ProjectSharingUiBinder uiBinder = GWT
         .create(ProjectSharingUiBinder.class);

   interface ProjectSharingUiBinder extends UiBinder<Widget, ProjectSharing>
   {
   }

   public ProjectSharing(JsArrayString initialUserList, 
                         final JsArrayString allUserList)
   {
      
      // populate a suggestion oracle with all of the user names from the server
      MultiWordSuggestOracle oracle = new MultiWordSuggestOracle();
      // oracle.addAll(JsArrayUtil.fromJsArrayString(allUserList));
      for (int i = 0; i < allUserList.length(); i++)
      {
         oracle.add(allUserList.get(i));
      }
      
      // create the autocomplete box for user name
      newUser_ = new SuggestBox(oracle);
      newUser_.addSelectionHandler(
            new SelectionHandler<Suggestion>()
      {
         @Override
         public void onSelection(SelectionEvent<Suggestion> event)
         {
            addUserButton_.setEnabled(true);
         }
      });
      
      // when the value in the box changes, enable/disable the add button
      // appropriately
      newUser_.addValueChangeHandler(new ValueChangeHandler<String>()
      {
         @Override
         public void onValueChange(ValueChangeEvent<String> event)
         {
            addUserButton_.setEnabled(JsArrayUtil.jsArrayStringContains(
                  allUserList, event.getValue()));
         }
      });
      newUser_.addKeyPressHandler(new KeyPressHandler()
      {
         @Override
         public void onKeyPress(KeyPressEvent arg0)
         {
            addUserButton_.setEnabled(JsArrayUtil.jsArrayStringContains(
                  allUserList, newUser_.getValue()));
            
         }
      });

      initWidget(uiBinder.createAndBindUi(this));
      
      if (initialUserList != null)
      {
         for (int i = 0; i < initialUserList.length(); i++)
         {
            sharedUsersList_.addItem(
                  new ProjectUserWidget(initialUserList.get(i)));
         }
      }
      
      addUserButton_.addClickHandler(new ClickHandler()
      {
         @Override
         public void onClick(ClickEvent event)
         {
            sharedUsersList_.addItem(
                  new ProjectUserWidget(newUser_.getText()));
         }
      });
      addUserButton_.setEnabled(false);
      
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
      sharedUsersList_.setEmptyText("This project is not currently " +
            "shared with anyone.");
   }
   
   public JsArrayString getSharedUsers()
   {
      JsArrayString users = JsArrayString.createArray().cast();
      for (int i = 0; i < sharedUsersList_.getItemCount(); i++)
      {
         users.push(sharedUsersList_.getItemAtIdx(i).getUsername());
      }
      return users;
   }
   
   @UiField WidgetListBox<ProjectUserWidget> sharedUsersList_;
   @UiField ThemedButton addUserButton_;
   @UiField ThemedButton removeUserButton_;
   @UiField(provided = true) SuggestBox newUser_; 
}
