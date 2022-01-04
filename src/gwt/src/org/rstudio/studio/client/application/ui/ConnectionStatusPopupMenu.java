/*
 * ConnectionStatusPopupMenu.java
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

import java.util.function.Consumer;

import com.google.gwt.aria.client.Roles;
import com.google.gwt.core.client.GWT;
import com.google.gwt.user.client.Command;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.ImageResource;

import org.rstudio.core.client.SessionServer;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.widget.CheckableMenuItem;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.widget.ToolbarMenuButton;
import org.rstudio.core.client.widget.ScrollableToolbarPopupMenu;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.LauncherServerEvent;
import org.rstudio.studio.client.application.events.LauncherServerHandler;
import org.rstudio.studio.client.workbench.commands.Commands;

public class ConnectionStatusPopupMenu extends ScrollableToolbarPopupMenu
                                       implements LauncherServerHandler
{
   public ConnectionStatusPopupMenu(Commands commands,
                                    EventBus events,
                                    Consumer<SessionServer> onSelection)
   {
      commands_ = commands;
      events.addHandler(LauncherServerEvent.TYPE, this);
      onSelection_ = onSelection;

      // initialize toolbar button
      toolbarButton_ = new ToolbarMenuButton(
            ToolbarButton.NoText,
            ToolbarButton.NoTitle,
            RESOURCES.connectionStatusLocal(),
            this,
            true);

      if (!Desktop.hasDesktopFrame())
         return;

      buildMenu();
   }

   public void onLauncherServerEvent(LauncherServerEvent event)
   {
      switch (event.eventType())
      {
         case LauncherServerSettingsChanged:
            buildMenu();
            break;
      }
   }

   private void buildMenu()
   {
      clearItems();

      toolbarButton_.setText("Local");
      Roles.getButtonRole().setAriaLabelProperty(toolbarButton_.getElement(), "Connected to Local Desktop Session");

      Desktop.getFrame().getSessionServer(connectedServer -> {
         if (connectedServer.getName() != null) {
            boolean isHttps = connectedServer.getUrl().indexOf("https") == 0;

            toolbarButton_.setLeftImage(isHttps ?
                  RESOURCES.connectionStatusRemoteHttps() :
                  RESOURCES.connectionStatusRemoteHttp());
            toolbarButton_.setText(StringUtil.truncate(connectedServer.getName(), 25, "..."));
            Roles.getButtonRole().setAriaLabelProperty(toolbarButton_.getElement(), "Connected to " + connectedServer.getName());
         }

         Desktop.getFrame().getSessionServers(servers -> {
            // add a menu entry for a local desktop session
            addItem(new ConnectionStatusPopupMenu.MenuItem(null, !Desktop.isRemoteDesktop(),
                  (Command) () -> notify(null)));

            addSeparator();

            // add menu entries for each available session server
            for (int i = 0; i < servers.length(); ++i)
            {
               final SessionServer server = servers.get(i);

               if (connectedServer.getName() != null)
               {
                  // if we're currently connected to this session server remotely, check it
                  addItem(new ConnectionStatusPopupMenu.MenuItem(server,
                        server.getName() == connectedServer.getName(),
                        (Command) () -> notify(server)));
               }
               else
               {
                  // otherwise just add it unchecked
                  addItem(new ConnectionStatusPopupMenu.MenuItem(server, false,
                        (Command) () -> notify(server)));
               }
            }

            if (servers.length() > 0)
            {
               addSeparator();
            }

            addItem(commands_.showSessionServerOptionsDialog().createMenuItem(false));
         });
      });
   }

   public ToolbarMenuButton getToolbarButton()
   {
      return toolbarButton_;
   }

   private void notify(SessionServer server)
   {
      onSelection_.accept(server);
   }

   interface Resources extends ClientBundle
   {
      @Source("connectionStatusLocal.png")
      ImageResource connectionStatusLocal();

      @Source("connectionStatusRemoteHttp.png")
      ImageResource connectionStatusRemoteHttp();

      @Source("connectionStatusRemoteHttps.png")
      ImageResource connectionStatusRemoteHttps();
   }

   private static final Resources RESOURCES = (Resources) GWT.create(Resources.class);

   class MenuItem extends CheckableMenuItem
   {
      public MenuItem(SessionServer server, boolean isChecked, Command command)
      {
         super(server == null ? "Local Desktop Session" :
               StringUtil.truncate(server.getName(), 45, "..."));

         label_ = server == null ? "Local Desktop Session" :
               StringUtil.truncate(server.getName(), 45, "...");
         isChecked_ = isChecked;
         command_ = command;

         onStateChanged();
      }

      @Override
      public String getLabel()
      {
         return label_;
      }

      @Override
      public boolean isChecked()
      {
         return isChecked_;
      }

      @Override
      public void onInvoked()
      {
         command_.execute();
      }

      private String label_;
      private boolean isChecked_;
      private Command command_;
   }

   private final Commands commands_;
   private final Consumer<SessionServer> onSelection_;
   private final ToolbarMenuButton toolbarButton_;
}
