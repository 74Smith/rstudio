/*
 * DatabricksNewConnectionRequestParams.java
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

package org.rstudio.studio.client.workbench.views.databricks.message;

import com.google.gwt.core.client.JavaScriptObject;

/**
 * The parameters provided are based on the Databricks ClusterDetails object.
 * See src/client/databricks/model.ts in the posit-databricks-ui repo.
 */
public class DatabricksNewConnectionRequestParams extends JavaScriptObject
{
   protected DatabricksNewConnectionRequestParams() {}

   public final native String getProperty(String property) /*-{
      return this[property];
   }-*/;

   public final String getClusterId() {
      return getProperty("cluster_id");
   }

   public final String getClusterName() {
      return getProperty("cluster_name");
   }
}
