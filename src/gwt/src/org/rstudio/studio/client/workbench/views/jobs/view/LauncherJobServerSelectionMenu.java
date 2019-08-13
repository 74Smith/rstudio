/*
 * LauncherJobServerSelectionMenu.java
 *
 * Copyright (C) 2019 by RStudio, Inc.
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
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.gwt.user.client.Command;
import org.rstudio.core.client.SessionServer;
import org.rstudio.core.client.widget.CheckableMenuItem;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.studio.client.application.Desktop;

import java.util.function.Consumer;

public class LauncherJobServerSelectionMenu extends ToolbarPopupMenu
{
   public LauncherJobServerSelectionMenu()
   {
      if (!Desktop.isRemoteDesktop())
         return;

      Desktop.getFrame().getSessionServer(connectedServer -> {
         Desktop.getFrame().getSessionServers(servers -> {
            for (int i = 0; i < servers.length(); ++i)
            {
               final SessionServer server = servers.get(i);
               addItem(new SessionServerMenuItem(server,
                     server.getName() == connectedServer.getName(), (Command) () -> setCheckedServer(server)));
            }
         });
      });
   }

   public void addCheckedItemChangedHandler(Consumer<SessionServer> onCheckedItemChanged)
   {
      onCheckedItemChanged_ = onCheckedItemChanged;

      // fire a change event for the currently selected server, if any
      // this allows the caller to get the last sent event that they missed out on
      // as a result of construction timing issues
      fireChangedEvent();
   }

   private void setCheckedServer(SessionServer server)
   {
      for (int i = 0; i < getItemCount(); ++i)
      {
         SessionServerMenuItem item = (SessionServerMenuItem)getMenuItems().get(i);
         item.check(item.getLabel() == server.getName());
      }

      checkedServer_ = server;
      fireChangedEvent();
   }

   private void fireChangedEvent()
   {
      if (checkedServer_ != null && onCheckedItemChanged_ != null)
      {
         onCheckedItemChanged_.accept(checkedServer_);
      }
   }

   class SessionServerMenuItem extends CheckableMenuItem
   {
      public SessionServerMenuItem(SessionServer server, boolean isChecked, Command command)
      {
         super(server.getName());
         label_ = server.getName();

         isChecked_ = isChecked;
         if (isChecked_)
         {
            checkedServer_ = server;
            fireChangedEvent();
         }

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
         isChecked_ = true;
         command_.execute();
      }

      public void check(boolean isChecked)
      {
         isChecked_ = isChecked;
         super.setChecked(isChecked);
         onStateChanged();
      }

      private String label_;
      private boolean isChecked_;
      private Command command_;
   }

   private Consumer<SessionServer> onCheckedItemChanged_;
   private SessionServer checkedServer_;
}
