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
import org.rstudio.core.client.widget.Operation;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.studio.client.common.HelpLink;
import org.rstudio.studio.client.workbench.views.connections.model.ConnectionOptions;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionContext;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionInfo;
import org.rstudio.studio.client.workbench.views.connections.ui.NewConnectionShinyHost;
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
                                     ProgressOperationWithInput<ConnectionOptions> operation,
                                     Operation cancelOperation)
   {
      super(constants_.databricksNewConnectionForCluster(params.getClusterName()),
            Roles.getDialogRole(),
            operation,
            cancelOperation);

      // There should only be one connections item in the context at this time.
      // If there are more, we'll need to support adding a "page" for each
      // databricks connection option in the dialog.
      info_ = context.getConnectionsItem(0);

      // [depends on sparklyr/pysparklyr]
      // TODO: remove code related to this check once pysparklyr is available on CRAN
      // Until a version of pysparklyr implementing the IDE Connections Contract for
      // Databricks Connect is available on CRAN, a user will need to manually install
      // pysparklyr via `remotes::install_github("mlverse/pysparklyr", ref = "main")`.
      // If the user is not aware of this, we'll use a hardcoded snippet so that they
      // are still able to connect, but without the pysparklyr enhancements.
      usingPysparklyr_ = info_.getPackage().equals("pysparklyr");

      if (!usingPysparklyr_) {
         info_.setSnippet("library(sparklyr)\n" + //
            "sc <- spark_connect(method = \"databricks_connect\", cluster_id = \"${1: Cluster ID}\")");
         initialKeyValues_.put("Cluster ID", params.getClusterId());
      }
   }

   @Override
   protected Widget createMainWidget()
   {
      if (!usingPysparklyr_) {
         snippetContents_ = new NewConnectionSnippetHost();
         snippetContents_.onBeforeActivate(null, info_, initialKeyValues_);
         return snippetContents_;
      }
      contents_ = new NewConnectionShinyHost();
      contents_.onBeforeActivate(null, info_);
      return contents_;
   }

   @Override
   protected ConnectionOptions collectInput()
   {
      if (!usingPysparklyr_) {
         return snippetContents_.collectInput();
      }
      return contents_.collectInput();
   }

   @Override
   protected void onDialogShown()
   {
      super.onDialogShown();

      if (!usingPysparklyr_) {
         HelpLink helpLink = new HelpLink(
            constants_.databricksUsingDatabricksConnect("Databricks Connect (DBR 13+)"),
            "https://spark.rstudio.com/deployment/databricks-spark-connect.html#databricks-connect-ml-13",
            false,
            false);
         addLeftWidget(helpLink);
         return;
      }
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

   @Override
   protected void onUnload()
   {
      super.onUnload();

      if (!usingPysparklyr_) {
         return;
      }
      // Quit the shiny app when the dialog is closing to avoid
      // keeping the R session busy.
      contents_.onDeactivate(null);
   }

   private boolean usingPysparklyr_;
   private HashMap<String, String> initialKeyValues_ = new HashMap<>();
   private NewConnectionSnippetHost snippetContents_;

   private NewConnectionShinyHost contents_;
   private NewConnectionInfo info_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
