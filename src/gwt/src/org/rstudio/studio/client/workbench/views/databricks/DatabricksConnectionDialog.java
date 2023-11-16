/*
 * DatabricksConnectionDialog.java
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
package org.rstudio.studio.client.workbench.views.databricks;

import com.google.gwt.aria.client.Roles;
import com.google.gwt.core.client.GWT;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;

import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.studio.client.common.HelpLink;
import org.rstudio.studio.client.workbench.views.connections.model.ConnectionOptions;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionContext;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionInfo;
import org.rstudio.studio.client.workbench.views.connections.ui.NewConnectionShinyHost;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksNewConnectionRequestParams;

public class DatabricksConnectionDialog extends ModalDialog<ConnectionOptions>
{
   @Inject
   private void initialize()
   {
   }

   public DatabricksConnectionDialog(DatabricksNewConnectionRequestParams params,
                                     NewConnectionContext context,
                                     ProgressOperationWithInput<ConnectionOptions> operation)
   {
      super(constants_.databricksNewConnectionForCluster(params.getClusterName()), Roles.getDialogRole(), operation);

      // There should only be one connections item in the context at this time.
      // If there are more, we'll need to support adding a "page" for each
      // databricks connection option in the dialog.
      info_ = context.getConnectionsItem(0);
   }

   @Override
   protected Widget createMainWidget()
   {
      contents_ = new NewConnectionShinyHost();
      contents_.onBeforeActivate(null, info_);
      initCancelButton();
      return contents_;
   }

   @Override
   protected ConnectionOptions collectInput()
   {
      return contents_.collectInput();
   }

   @Override
   protected void onDialogShown()
   {
      super.onDialogShown();

      if (info_.getHelp() != null)
      {
         HelpLink helpLink = new HelpLink(
            constants_.databricksUsingDatabricksConnect(info_.getName()),
            info_.getHelp(),
            false,
            false);

         addLeftWidget(helpLink);
      }
   }

   /**
    * Sets a custom cancel button click handled which will shut down
    * the shiny app in addition to closing the dialog.
    */
   private void initCancelButton() {
      getCancelButton().addClickHandler(event -> {
         contents_.onDeactivate(null);
      });
   }

   private NewConnectionShinyHost contents_;
   private NewConnectionInfo info_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
