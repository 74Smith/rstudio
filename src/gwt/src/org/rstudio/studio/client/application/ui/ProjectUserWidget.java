/*
 * ProjectUserWidget.java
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
package org.rstudio.studio.client.application.ui;

import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.dom.DomUtils;
import org.rstudio.core.client.widget.ProjectUserContents;
import org.rstudio.core.client.widget.SoftDismissPopupPanel;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.projects.model.ProjectUser;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;

import com.google.gwt.core.client.Scheduler;
import com.google.gwt.core.shared.GWT;
import com.google.gwt.dom.client.Document;
import com.google.gwt.dom.client.Style.Visibility;
import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import com.google.gwt.event.dom.client.MouseOutEvent;
import com.google.gwt.event.dom.client.MouseOutHandler;
import com.google.gwt.event.dom.client.MouseOverEvent;
import com.google.gwt.event.dom.client.MouseOverHandler;
import com.google.gwt.event.logical.shared.CloseEvent;
import com.google.gwt.event.logical.shared.CloseHandler;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.Timer;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.HTMLPanel;
import com.google.gwt.user.client.ui.Image;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.PopupPanel;
import com.google.gwt.user.client.ui.Widget;

public class ProjectUserWidget extends Composite
{
   public interface ProjectUserResources extends ClientBundle
   {
      @Source("ProjectUserWidget.css")
      ProjectUserStyle style();
      
      @Source("followingDecoration.png")
      ImageResource followingDecoration();
   }
   
   public interface ProjectUserStyle extends CssResource
   {
      String projectUserHost();
      String projectUser();
      String projectUserLetter();
      String projectUserOverflow();
      String descender();
      String followingDecorator();
   }

   public ProjectUserWidget(final ProjectsServerOperations server, 
         final ProjectUser user)
   {
      String firstLetter = StringUtil.substring(user.getDisplayName().toUpperCase(), 0, 1);
      host_ = new HTMLPanel("");
      host_.addStyleName(RESOURCES.style().projectUserHost());
      final Label letter = new Label(firstLetter);
      letter.addStyleName(RESOURCES.style().projectUser());
      letter.addStyleName(RESOURCES.style().projectUserLetter());
      letter_ = letter;
      server_ = server;
      sessionId_ = user.getSessionId();
      
      // add user's distinctive background color
      letter.getElement().getStyle().setBackgroundColor(user.getColor());
      
      // the letter J has a descender that makes it look uncentered, so adjust
      // the margins to compensate
      if (firstLetter.equals("J"))
      {
         letter.addStyleName(RESOURCES.style().descender());
      }

      letter.addClickHandler(new ClickHandler()
      {
         @Override
         public void onClick(ClickEvent arg0)
         {
            showUserDetails();
         }
      });

      final Timer tooltipTimer = new Timer()
      {
         @Override
         public void run()
         {
            showUserDetails();
         }
      };

      letter.addDomHandler(new MouseOverHandler()
      {
         @Override
         public void onMouseOver(MouseOverEvent arg0)
         {
            tooltipTimer.schedule(200);
         }
      }, MouseOverEvent.getType());

      letter.addDomHandler(new MouseOutHandler()
      {
         @Override
         public void onMouseOut(MouseOutEvent arg0)
         {
            tooltipTimer.cancel();
         }
      }, MouseOutEvent.getType());
      
      host_.add(letter);
      initWidget(host_);
   }
   
   private void showUserDetails()
   {
      // if the panel's already up, the second click closes it
      if (panel_ != null)
      {
         cleanPanel();
         return;
      }

      server_.getProjectUser(sessionId_, 
            new ServerRequestCallback<ProjectUser>()
      {
         @Override
         public void onResponseReceived(ProjectUser projectUser)
         {
            createUserPopup(projectUser);
         }

         @Override
         public void onError(ServerError error)
         {
            GlobalDisplay display = 
                  RStudioGinjector.INSTANCE.getGlobalDisplay();
            if (error.getCause().getCode() == 2)
            {
               // this is the code returned when the user file isn't 
               // present; treat it differently than generic errors
               display.showMessage(GlobalDisplay.MSG_INFO, 
                     "User no longer present", 
                     "This user session was ended by its owner, or " +
                     "has been temporarily suspended due to inactivity.");
            }
            else
            {
               display.showErrorMessage(
                      "User details not found", 
                      "RStudio could locate details for this user. \n\n" +
                      error.getMessage());
            }
         }
      });
   }
   
   private void createUserPopup(final ProjectUser user)
   {
      ProjectUserContents panelContents = new ProjectUserContents(user, 
            followingDecorator_ != null,
            following_,
            new Command()
            {
               @Override
               public void execute()
               {
                  cleanPanel();
               }
            });
      createPopupWithContents(panelContents, true);
   }
   
   private void createPopupWithContents(Widget contents, boolean userInitiated)
   {
      panel_ = new SoftDismissPopupPanel(userInitiated ? 
            1000 : 2000, userInitiated, this);
      panel_.setWidget(contents);
      
      // we make the panel initially invisible so we can compute its position
      // without flickering
      panel_.getElement().getStyle().setVisibility(Visibility.HIDDEN);
      panel_.show();
      Scheduler.get().scheduleDeferred(new Scheduler.ScheduledCommand()
      {
         @Override
         public void execute()
         {
            // ensure we still have a panel (could get yanked if user closes
            // panel before event loop returns)
            if (panel_ == null)
               return;

            // center the panel on the letter
            panel_.setPopupPosition(
                  (DomUtils.leftRelativeTo(Document.get().getBody(), 
                        letter_.getElement()) + 
                  (letter_.getOffsetWidth() / 2)) - 
                   (panel_.getOffsetWidth() / 2),
                  DomUtils.topRelativeTo(Document.get().getBody(), 
                        letter_.getElement()) + 
                  (letter_.getOffsetHeight() + 5));
            panel_.getElement().getStyle().setVisibility(Visibility.VISIBLE);
         }
      });
      panel_.addCloseHandler(new CloseHandler<PopupPanel>()
      {
         @Override
         public void onClose(CloseEvent<PopupPanel> arg0)
         {
            cleanPanel();
         }
      });
   }
   
   public void cleanPanel()
   {
      if (panel_ != null)
      {
         panel_.hide();
         panel_ = null;
      }
   }
   
   public void setFollowing(boolean following)
   {
      if (followingDecorator_ == null && following)
      {
         followingDecorator_ = new Image(RESOURCES.followingDecoration());
         followingDecorator_.addStyleName(
               RESOURCES.style().followingDecorator());
         host_.add(followingDecorator_);
      }
      else if (followingDecorator_ != null && !following)
      {
         host_.remove(followingDecorator_);
         followingDecorator_ = null;
      }
   }
   
   public void showFollowedNotification(ProjectUser user, boolean following)
   {
      cleanPanel();
      following_ = following;
      createPopupWithContents(new ProjectUserFollowNotification(
            user, following), false);
   }

   private final String sessionId_;
   private final ProjectsServerOperations server_;
   
   public static ProjectUserResources RESOURCES = (ProjectUserResources)
         GWT.create(ProjectUserResources.class); 
   static
   {
      RESOURCES.style().ensureInjected();
   }
   
   private final Label letter_;
   private final HTMLPanel host_;

   private PopupPanel panel_;
   private Image followingDecorator_;
   private boolean following_ = false;
}
