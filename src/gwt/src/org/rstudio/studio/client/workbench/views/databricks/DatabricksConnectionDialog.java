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

import java.util.HashMap;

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

   public DatabricksConnectionDialog(DatabricksNewConnectionRequestParams params,
                                     NewConnectionContext context,
                                     ProgressOperationWithInput<ConnectionOptions> operation)
   {
      super(constants_.databricksNewConnectionForCluster(params.getClusterName()), Roles.getDialogRole(), operation);

      // There should only be one connections item in the context at this time.
      // If there are more, we'll need to support adding a "page" for each
      // databricks connection option in the dialog.
      info_ = context.getConnectionsItem(0);

      // [depends on sparklyr/pysparklyr]
      // temporarily set the snippet to a sparklyr snippet used to connect to databricks
      // once sparklyr/pysparklyr are updated to support databricks, we can remove this,
      // as the snippet will already be set
      info_.setSnippet("library(sparklyr)\n" + //
         "sc <- spark_connect(method = \"databricks_connect\", cluster_id = \"${1: Cluster ID}\")");

      initialKeyValues_.put("Cluster ID", params.getClusterId());
   }

   @Override
   protected Widget createMainWidget()
   {
      contents_ = new NewConnectionSnippetHost();
      contents_.onBeforeActivate(null, info_, initialKeyValues_);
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
            "Databricks Connection Help",
            info_.getHelp(),
            false,
            false);

         addLeftWidget(helpLink);
      }
   }

   private NewConnectionSnippetHost contents_;
   private NewConnectionInfo info_;
   private HashMap<String, String> initialKeyValues_ = new HashMap<>();
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
