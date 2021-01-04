/*
 * ProjectSharing.java
 *
 * Copyright (C) 2021 by RStudio, PBC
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

import java.util.ArrayList;
import java.util.List;

import com.google.gwt.user.client.ui.Label;
import org.rstudio.core.client.CommandWithArg;
import org.rstudio.core.client.JsArrayUtil;
import org.rstudio.core.client.widget.AutocompleteComboBox;
import org.rstudio.core.client.widget.FormLabel;
import org.rstudio.core.client.widget.ThemedButton;
import org.rstudio.core.client.widget.WidgetListBox;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.common.HelpLink;
import org.rstudio.studio.client.projects.model.ProjectUserRole;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.core.client.Scheduler;
import com.google.gwt.dom.client.Style.Unit;
import com.google.gwt.event.dom.client.BlurEvent;
import com.google.gwt.event.dom.client.BlurHandler;
import com.google.gwt.event.dom.client.ChangeEvent;
import com.google.gwt.event.dom.client.ChangeHandler;
import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import com.google.gwt.event.dom.client.FocusEvent;
import com.google.gwt.event.dom.client.FocusHandler;
import com.google.gwt.event.dom.client.KeyCodes;
import com.google.gwt.event.dom.client.KeyDownEvent;
import com.google.gwt.event.dom.client.KeyDownHandler;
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
import com.google.gwt.user.client.ui.TextBox;
import com.google.gwt.user.client.ui.Widget;
import com.google.gwt.user.client.ui.SuggestOracle.Suggestion;

public class ProjectSharing extends Composite
{

   private static ProjectSharingUiBinder uiBinder = GWT
         .create(ProjectSharingUiBinder.class);

   interface ProjectSharingUiBinder extends UiBinder<Widget, ProjectSharing>
   {
   }

   public ProjectSharing(JsArray<ProjectUserRole> initialUserList, 
                         final JsArrayString allUserList,
                         final CommandWithArg<Boolean> setEnterDisabled,
                         boolean showServerUsers)
   {
      // populate a suggestion oracle with all of the user names from the server
      MultiWordSuggestOracle oracle = new MultiWordSuggestOracle();

      ArrayList<String> allUsers = JsArrayUtil.fromJsArrayString(allUserList);
      oracle.addAll(allUsers);
      oracle.setDefaultSuggestionsFromText(allUsers);
      
      // create the autocomplete box for user name
      newUser_ = new AutocompleteComboBox(oracle);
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
         public void onKeyPress(KeyPressEvent event)
         {
            addUserButton_.setEnabled(JsArrayUtil.jsArrayStringContains(
                  allUserList, newUser_.getValue()));
         }
      });
      
      newUser_.addKeyDownHandler(new KeyDownHandler()
      {
         @Override
         public void onKeyDown(KeyDownEvent event)
         {
            // if the user presses Enter in the textbox, add the user
            if (event.getNativeEvent().getKeyCode() == KeyCodes.KEY_ENTER &&
                addUserButton_.isEnabled())
            {
               addUserButton_.click();
               event.preventDefault();
            }
         }
      });
      
      // when the new user textbox is focused, enter shouldn't close the
      // dialog
      newUser_.addEntryDomHandler(new FocusHandler()
      {
         @Override
         public void onFocus(FocusEvent event)
         {
            setEnterDisabled.execute(true);
         }
      }, FocusEvent.getType());
      newUser_.addEntryDomHandler(new BlurHandler()
      {
         @Override
         public void onBlur(BlurEvent event)
         {
            setEnterDisabled.execute(false);
         }
      }, BlurEvent.getType());

      initWidget(uiBinder.createAndBindUi(this));
      usersListLabel_.setFor(sharedUsersList_);

      urlLabel_.setFor(urlBox_);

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
            // ignore if no text
            if (newUser_.getText().trim().isEmpty())
               return;

            // check for duplicate users
            List<ProjectUserWidget> users = sharedUsersList_.getItems(); 
            for (ProjectUserWidget userWidget: users)
            {
               if (userWidget.getUserRole().getUsername() == newUser_.getText())
               {
                  RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
                        "Duplicate user", 
                        "This project is already shared with '" + 
                              newUser_.getText() + "'.");
                  newUser_.setText("");
                  return;
               }
            }
            
            // ensure the user is in the list of all users -- we should 
            // generally disable in this case, but let's be safe
            boolean found = false;
            for (int i = 0; i < allUserList.length(); i++)
            {
               if (allUserList.get(i) == newUser_.getText())
               {
                  found = true;
                  break;
               }
            }
            if (found)
            {
               // add the new user to the list
               sharedUsersList_.addItem(
                     new ProjectUserWidget(ProjectUserRole.create(
                           newUser_.getText(), 
                           ProjectUserRole.ROLE_COLLABORATOR)));
               isDirty_ = true;
            }
            else
            {
               RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
                     "User does not exist", 
                     "No user could be found with the username '" + 
                     newUser_.getText());
            }
            newUser_.setText("");
         }
      });
      addUserButton_.setEnabled(false);
      
      removeUserButton_.addClickHandler(new ClickHandler()
      {
         @Override
         public void onClick(ClickEvent event)
         {
            if (sharedUsersList_.getSelectedIndex() >= 0)
            {
               ProjectUserRole userRole = 
                     sharedUsersList_.getSelectedItem().getUserRole();
               if (userRole.getRole() == ProjectUserRole.ROLE_OWNER)
               {
                  RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
                        "Can't remove project owner", 
                        "The user '" + 
                        sharedUsersList_.getSelectedItem().getUserRole()
                                        .getUsername() +
                        "' is the project's owner and cannot be removed.");
                  return;
               } 
               else if (userRole.getUsername() == 
                     RStudioGinjector.INSTANCE.getSession().getSessionInfo()
                                                           .getUserIdentity())
               {
                  RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
                        "Attempt to remove self", 
                        "You cannot remove your own account from the list of " +
                        "those with whom the project is shared. Ask the " +
                        "project owner to remove you.");
                  return;
               }
               sharedUsersList_.removeItem(sharedUsersList_.getSelectedIndex());
               isDirty_ = true;
            }
         }
      });
      
      sharedUsersList_.addChangeHandler(new ChangeHandler()
      {
         @Override
         public void onChange(ChangeEvent event)
         {
            // disable removing project owner and self from list
            ProjectUserWidget userWidget = sharedUsersList_.getSelectedItem();
            if (userWidget != null)
            {
               ProjectUserRole userRole = userWidget.getUserRole();
               if (userRole.getRole() == ProjectUserRole.ROLE_OWNER ||
                   userRole.getUsername() == 
                     RStudioGinjector.INSTANCE.getSession().getSessionInfo()
                                                           .getUserIdentity())
               {
                  removeUserButton_.setEnabled(false);
                  return;
               }
            }
            
            // otherwise, set enabled state based on whether there's anyone to
            // remove 
            removeUserButton_.setEnabled(sharedUsersList_.getItemCount() > 0);
         }
      });
      
      removeUserButton_.setEnabled(false);
      sharedUsersList_.setEmptyText("This project is not currently shared.");
      
      // focus the new user textbox initially 
      Scheduler.get().scheduleDeferred(new Scheduler.ScheduledCommand()
      {
         @Override
         public void execute()
         {
            newUser_.setFocus(true);
         }
      });
      
      // set the project URL, and select it if the user clicks on the box
      urlBox_.setText(GWT.getHostPageBaseURL());
      urlBox_.addClickHandler(new ClickHandler()
      {
         
         @Override
         public void onClick(ClickEvent arg0)
         {
            urlBox_.selectAll();
         }
      });

      addUserButton_.getElement().getStyle().setMarginLeft(0, Unit.PX);
      addUserButton_.getElement().getStyle().setMarginRight(-1, Unit.PX);
      
      helpLink_.setLink("project_sharing");
      helpLink_.setCaption("Project Sharing");
      helpLink_.setWithVersionInfo(true);

      if (!showServerUsers)
      {
         String text = infoLabel_.getText();
         text += " You may only share your project with users that have signed in to RStudio previously.";
         infoLabel_.setText(text);
      }
   }
   
   public boolean isDirty()
   {
      return isDirty_;
   }
   
   public JsArrayString getSharedUsers()
   {
      JsArrayString users = JsArrayString.createArray().cast();
      for (int i = 0; i < sharedUsersList_.getItemCount(); i++)
      {
         ProjectUserRole userRole = 
               sharedUsersList_.getItemAtIdx(i).getUserRole();
         if (userRole.getRole() != ProjectUserRole.ROLE_OWNER)
            users.push(userRole.getUsername());
      }
      return users;
   }
   
   boolean isDirty_ = false;
   @UiField FormLabel usersListLabel_;
   @UiField WidgetListBox<ProjectUserWidget> sharedUsersList_;
   @UiField FormLabel urlLabel_;
   @UiField FormLabel infoLabel_;
   @UiField TextBox urlBox_;
   @UiField ThemedButton addUserButton_;
   @UiField ThemedButton removeUserButton_;
   @UiField(provided = true) AutocompleteComboBox newUser_; 
   @UiField HelpLink helpLink_;
}
