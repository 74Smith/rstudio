/*
 * CredentialsPopupMenu.java
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

package org.rstudio.studio.client.application.ui.impl;

import org.rstudio.core.client.Debug;
import org.rstudio.core.client.command.AppCommand;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.widget.ToolbarMenuButton;
import org.rstudio.core.client.widget.ToolbarPopupMenu;
import org.rstudio.studio.client.workbench.model.SessionInfo;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksAuthenticationState;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksServerOperations;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;

import com.google.gwt.core.client.GWT;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.ui.MenuItem;
import com.google.gwt.user.client.ui.Widget;

public class CredentialsPopupMenu extends ToolbarPopupMenu
{
   public CredentialsPopupMenu(SessionInfo sessionInfo,
                               DatabricksServerOperations server,
                               Widget separator)
   {
      super();
      separator_ = separator;
      toolbarButton_ = new ToolbarMenuButton(
            ToolbarButton.NoText,
            "Workbench-managed Credentials",
            new ImageResource2x(RES.key2x()),
            this,
            true);

      noneItem_ = new MenuItem("No Managed Credentials", false, () -> {});
      noneItem_.setEnabled(false);

      // AWS credential information is static and available from the session
      // info.
      if (!sessionInfo.getAwsRoleArn().isEmpty())
      {
         String label = AppCommand.formatMenuLabel(
               new ImageResource2x(RES.aws2x()),
               "Role: " + sessionInfo.getAwsRoleArn(),
               true,
               null);

         awsItem_ = new MenuItem(label, true /* as HTML */, () -> {});
         awsItem_.setEnabled(false);
         awsItem_.setTitle("AWS Role: " + sessionInfo.getAwsRoleArn());
         addItem(awsItem_);
      }

      // The Snowflake role is also static.
      if (!sessionInfo.getSnowflakeRole().isEmpty())
      {
         String label = AppCommand.formatMenuLabel(
               new ImageResource2x(RES.snowflake2x()),
               "Role: " + sessionInfo.getSnowflakeRole(),
               true,
               null);

         snowflakeItem_ = new MenuItem(label, true /* as HTML */, () -> {});
         snowflakeItem_.setEnabled(false);
         snowflakeItem_.setTitle("Snowflake Role: " + sessionInfo.getSnowflakeRole());

         // Draw a separator between credentials, but only if more than one is
         // present.
         if (awsItem_ != null)
            addSeparator();

         addItem(snowflakeItem_);
      }

      if (awsItem_ == null && snowflakeItem_ == null)
      {
         addItem(noneItem_);
      }

      // The Databricks username, on the other hand, requires an RPC call.
      server.getDatabricksAuthenticationState(new ServerRequestCallback<DatabricksAuthenticationState>()
      {
         @Override
         public void onResponseReceived(DatabricksAuthenticationState response)
         {
            if (response.getUsername() != "")
            {
               setDatabricksUsername(response.getUsername());
            }
         }

         @Override
         public void onError(ServerError error)
         {
            Debug.logError(error);
         }
      });
   }

   public ToolbarButton getToolbarButton()
   {
      return toolbarButton_;
   }

   private void setDatabricksUsername(String username)
   {
      clearItems();

      String label = AppCommand.formatMenuLabel(
            new ImageResource2x(RES.databricks2x()),
            "User: " + username,
            true,
            null);

      databricksItem_ = new MenuItem(label, true /* as HTML */, () -> {});
      databricksItem_.setEnabled(false);
      databricksItem_.setTitle("Databricks User: " + username);

      if (awsItem_ != null)
      {
         addItem(awsItem_);
         addSeparator();
      }

      addItem(databricksItem_);

      if (snowflakeItem_ != null)
      {
         addSeparator();
         addItem(snowflakeItem_);
      }
   }

   interface Resources extends ClientBundle
   {
      ImageResource aws2x();

      ImageResource databricks2x();

      ImageResource key2x();

      ImageResource snowflake2x();
   }


   private static final Resources RES = (Resources) GWT.create(Resources.class);

   private Widget separator_;
   private ToolbarMenuButton toolbarButton_;
   private MenuItem awsItem_;
   private MenuItem databricksItem_;
   private MenuItem snowflakeItem_;
   private MenuItem noneItem_;
}
