/*
 * WebApplicationHeaderOverlay.java
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT ANY
 * EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

package org.rstudio.studio.client.application.ui.impl;

import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.BrowseCap;
import org.rstudio.core.client.SessionServer;
import org.rstudio.core.client.widget.Operation;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.command.AppMenuBar;
import org.rstudio.core.client.dom.WindowEx;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.core.client.widget.ToolbarMenuButton;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.application.events.ApplicationVisibilityChangedEvent;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.SessionCountChangedEvent;
import org.rstudio.studio.client.application.events.SessionLabelChangedEvent;
import org.rstudio.studio.client.application.model.ActiveSession;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.application.ui.ConnectionStatusPopupMenu;
import org.rstudio.studio.client.application.ui.ProjectUserList;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.model.SessionInfo;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksServerOperations;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.dom.client.Style;
import com.google.gwt.dom.client.Style.Unit;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.ui.MenuItem;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;
import com.google.inject.Provider;

public class WebApplicationHeaderOverlay
{
   public interface Context
   {
      void addCommand(Widget widget);
      Widget addCommandSeparator();
      void addLeftCommand(Widget widget);
      void addLeftCommand(Widget widget, String width);
      void addRightCommand(Widget widget);
      Widget addRightCommandSeparator();
      void addProjectCommand(Widget widget);
      Widget addProjectCommandSeparator();
      void addProjectRightCommand(Widget widget);
      Widget addProjectRightCommandSeparator();
      void addUserCommand(Widget widget);
      AppMenuBar getMainMenu();
   }
   
   public WebApplicationHeaderOverlay()
   {  
      RStudioGinjector.INSTANCE.injectMembers(this);
   }
   
   interface Resources extends ClientBundle
   {
      @Source("serverHome_2x.png")
      ImageResource serverHome2x();
   }
   
   @Inject
   public void initialize(Commands commands,
                          ApplicationServerOperations server,
                          ProjectsServerOperations projectsServer,
                          DatabricksServerOperations databricksServer,
                          GlobalDisplay globalDisplay,
                          Provider<Session> pSession,
                          EventBus eventBus)
   {
      commands_ = commands;
      server_ = server;
      databricksServer_ = databricksServer;
      globalDisplay_ = globalDisplay;
      pSession_ = pSession;
      eventBus_ = eventBus;
      userList_ = new ProjectUserList(projectsServer);
   }

   public void addRVersionsToolbar(Context context)
   {
      SessionInfo sessionInfo = pSession_.get().getSessionInfo();

      // R versions (global toolbar)
      Widget separator = context.addProjectRightCommandSeparator();
      versionsPopupMenu_ =
            new VersionsPopupMenu(sessionInfo, separator, eventBus_, ElementIds.VERSIONS_POPUP_MENU);
      context.addProjectRightCommand(
            versionsPopupMenu_.getToolbarButton());
   }

   public void addConnectionStatusToolbar(Context context)
   {
      connectionStatusPopupMenu_ =
            new ConnectionStatusPopupMenu(commands_, eventBus_, (SessionServer server) -> changeSessionServer(server));
      context.addProjectRightCommand(connectionStatusPopupMenu_.getToolbarButton());
      context.addProjectRightCommandSeparator();
   }

   public void addSessionsToolbar(Context context)
   {
      SessionInfo sessionInfo = pSession_.get().getSessionInfo();

      if (isMultiSession())
      {
         sessionsMenu_ = new SessionsPopupMenu(server_,
               eventBus_,
               globalDisplay_,
               commands_);
         sessionsButton_ = new ToolbarMenuButton("Sessions",
               ToolbarButton.NoTitle,
               (ImageResource)null,
               sessionsMenu_,
               true);
         Style style = sessionsButton_.getElement().getStyle();
         if (BrowseCap.isFirefox())
         {
            style.setMarginTop(-3, Unit.PX);
            style.setMarginRight(3, Unit.PX);
         }
         else
         {
            style.setMarginTop(-1, Unit.PX);
            style.setMarginRight(7, Unit.PX);
         }
         context.addCommand(sessionsButton_);

         setSessionCount(sessionInfo.getActiveSessionCount());
         setSessionLabel(sessionInfo.getSessionLabel());
         eventBus_.addHandler(SessionCountChangedEvent.TYPE, new SessionCountChangedEvent.Handler()
         {
            @Override
            public void onSessionCountChanged(SessionCountChangedEvent event)
            {
               setSessionCount(event.getCount());
            }
         });

         eventBus_.addHandler(SessionLabelChangedEvent.TYPE, new SessionLabelChangedEvent.Handler()
         {
            @Override
            public void onSessionLabelChanged(SessionLabelChangedEvent event)
            {
               setSessionLabel(event.getLabel());
            }
         });

         // update session count when we become visible
         eventBus_.addHandler(ApplicationVisibilityChangedEvent.TYPE,
               new ApplicationVisibilityChangedEvent.Handler()
               {
                  @Override
                  public void onApplicationVisibilityChanged(
                        ApplicationVisibilityChangedEvent e)
                  {
                     // if we are becoming visible
                     if (!e.isHidden())
                     {
                        // get the session count and update it
                        server_.getActiveSessions(
                              GWT.getHostPageBaseURL(),
                              new SimpleRequestCallback<JsArray<ActiveSession>>() {
                                 @Override
                                 public void onResponseReceived(
                                       JsArray<ActiveSession> sessions)
                                 {
                                    setSessionCount(sessions.length());
                                 }
                              });
                     }
                  }
               });

         commands_.newSession().setDesc(
               sessionsMenu_.getNewSessionTooltip(isProject()));


         context.addCommand(commands_.newSession().createToolbarButton());
         context.addCommandSeparator();
      }
   }

   public void addCommands(Context context)
   {
      SessionInfo sessionInfo = pSession_.get().getSessionInfo();

      addSessionsToolbar(context);

      // R versions (alternate display in header)
      Widget altSeparator = context.addRightCommandSeparator();
      altVersionsMenu_ =
            new VersionsPopupMenu(sessionInfo, altSeparator, eventBus_, ElementIds.VERSIONS_POPUP_MENU + "_header");
      ToolbarButton altButton = altVersionsMenu_.getToolbarButton();
      Style btnStyle = altButton.getElement().getStyle();
      if (BrowseCap.isFirefox())
         btnStyle.setMarginTop(1, Unit.PX);
      else
         btnStyle.setMarginTop(2, Unit.PX);
      context.addRightCommand(altButton);

      // Homepage link (only for full UI)
      if (sessionInfo.getAllowFullUI())
      {
         ToolbarButton homeButton = new ToolbarButton(
               ToolbarButton.NoText,
               "Posit Workbench",
               new ImageResource2x(RESOURCES.serverHome2x()),
               (event) -> WindowEx.get().setLocationHref(sessionInfo.getUserHomePageUrl()));
         context.addUserCommand(homeButton);
      }

      context.addLeftCommand(userList_, "100%");

      addRVersionsToolbar(context);
      addCredentialsToolbar(context);
   }

   public void setGlobalToolbarVisible(Context context, boolean visible)
   {
      // show/hide versions menu
      altVersionsMenu_.setVisibility(!visible);
         
      // trim the main menu if we've added a bunch of other stuff to 
      // the right side 
      for (MenuItem menuItem : context.getMainMenu().getItems())
      {
         String text = menuItem.getText();
         if (text.equals("Plots") || text.equals("Build"))
            menuItem.setVisible(visible);
      }
   }
   
   public void addCredentialsToolbar(Context context)
   {
      if (!pSession_.get().getSessionInfo().getAllowFullUI())
         return;

      CredentialsPopupMenu menu = new CredentialsPopupMenu(
            pSession_.get().getSessionInfo(),
            databricksServer_,
            context.addProjectRightCommandSeparator());

      ToolbarButton btn = menu.getToolbarButton();

      // Pad the toolbar button from the edge of the toolbar.
      btn.getElement().getStyle().setMarginRight(8, Unit.PX);

      context.addProjectRightCommand(btn);
   }

   private boolean isProject()
   {
      return pSession_.get().getSessionInfo().getActiveProjectFile() != null;
   }
   
   private boolean isMultiSession()
   {
      return pSession_.get().getSessionInfo().getMultiSession();
   }

   private void setSessionsButton()
   {
      String text = "";
      if (count_ > 1)
         text += "(" + count_ + ")";
      if (!StringUtil.isNullOrEmpty(label_))
         text += " \u00b7 " + StringUtil.truncate(label_, 20, "...");
      sessionsButton_.setInfoText(text);
   }

   private void setSessionLabel(String label)
   {
      label_ = label;
      setSessionsButton();
   }

   private void setSessionCount(int count)
   {
      count_ = count;
      setSessionsButton();
   }

   private void changeSessionServer(SessionServer server)
   {
      String sessionLocation = server == null ? "a local session" : server.getName();
      globalDisplay_.showYesNoMessage(
            GlobalDisplay.MSG_QUESTION,
            "Connect to session server",
            "Are you sure you want to reconnect your desktop to " + sessionLocation + "?",
            new Operation() {
               @Override
               public void execute()
               {
                  Desktop.getFrame().reconnectToSessionServer(server);
               }
            },
            true);
   }

   private static final Resources RESOURCES =  
                              (Resources) GWT.create(Resources.class);
  
   
   private Commands commands_;
   
   private ApplicationServerOperations server_;
   private DatabricksServerOperations databricksServer_;
   private GlobalDisplay globalDisplay_;
   private EventBus eventBus_;
   private Provider<Session> pSession_;
   private ProjectUserList userList_;
   private VersionsPopupMenu versionsPopupMenu_;
   private VersionsPopupMenu altVersionsMenu_;
   private ConnectionStatusPopupMenu connectionStatusPopupMenu_;
   
   private ToolbarMenuButton sessionsButton_;
   private SessionsPopupMenu sessionsMenu_;

   private String label_;
   private int count_;
}
