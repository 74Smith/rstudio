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
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;

import org.rstudio.core.client.Debug;
import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.studio.client.common.HelpLink;
import org.rstudio.studio.client.workbench.views.connections.model.ConnectionOptions;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionContext;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionInfo;
import org.rstudio.studio.client.workbench.views.connections.ui.NewConnectionSnippetHost;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksNewConnectionRequestParams;

public class DatabricksConnectionDialog extends ModalDialog<ConnectionOptions>
{
   @Inject
   private void initialize()
   {
   }

   public DatabricksConnectionDialog(
      DatabricksNewConnectionRequestParams params,
      NewConnectionContext context,
      ProgressOperationWithInput<ConnectionOptions> operation
      )
   {
      super("New Databricks Connection: " + params.getClusterId(), Roles.getDialogRole(), operation);

      Debug.log(
         "[ide] new connection:" +
         "\n" + params.getClusterId() + 
         "\n" + params.getClusterName()
      );
      // TODO: figure out how to get the cluster ID into the snippet

      // There should only be one connections item in the context at this time.
      // If there are more, we'll need to support adding a "page" for each
      // databricks connection option in the dialog.
      info_ = context.getConnectionsItem(0);
      // temporarily set the snippet to a sparklyr snippet
      info_.setSnippet("library(sparklyr)\n" + //
         "sc <- spark_connect(method = \"databricks_connect\", cluster_id = \"${1: Cluster ID}\")");
      Debug.log("new connection info:\nname: " + info_.getName() + "\npackage: " + info_.getPackage() + "\nsnippet: " + info_.getSnippet() + "\nhelp: " + info_.getHelp() + "\nsubtype: " + info_.getSubtype() + "\ntype: " + info_.getType() + "\nversion: " + info_.getVersion() + "\nsource: " + info_.getSource());
   }

   @Override
   protected Widget createMainWidget() {
      contents_ = new NewConnectionSnippetHost();
      contents_.onBeforeActivate(null, info_);

      // TODO: for some reason there's an extra couple of `td`s in the table
      // <td width="60px">&nbsp;</td>
      // <td width="74px">&nbsp;</td>
      // Figure out what's causing this and fix it.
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

      // temporarily hardcode help link for dev purposes
      // if (info_.getHelp() != null) {
         HelpLink helpLink = new HelpLink(
            "Databricks Connection Help",
            "https://support.posit.co/hc/en-us/articles/115010915687", //info_.getHelp(),
            false,
            false);

         addLeftWidget(helpLink);
      // }
   }

   private NewConnectionSnippetHost contents_;
   private NewConnectionInfo info_;
}
