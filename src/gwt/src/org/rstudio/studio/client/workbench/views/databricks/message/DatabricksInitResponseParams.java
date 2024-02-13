/*
 * DatabricksInitResponseParams.java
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

import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksFeatureFlag;

import com.google.gwt.core.client.JavaScriptObject;

public class DatabricksInitResponseParams extends JavaScriptObject
{
   protected DatabricksInitResponseParams() {}

   public static native DatabricksInitResponseParams create() /*-{
      return {globalEnablement: {}};
   }-*/;

   public static DatabricksInitResponseParams getDefault() {
      DatabricksInitResponseParams params = DatabricksInitResponseParams.create();
      params.setStateControls(DatabricksFeatureFlag.ENABLED);
      params.setConnections(DatabricksFeatureFlag.ENABLED);
      return params;
   }

   public final native void setStateControls(String stateControls) /*-{
      this.stateControls = stateControls;
   }-*/;

   public final native String getStateControls() /*-{
      return this.stateControls;
   }-*/;

   public final native void setConnections(String connections) /*-{
      this.connections = connections;
   }-*/;

   public final native String getConnections() /*-{
      return this.connections;
   }-*/;

   public final native void setContent(String content) /*-{
      this.globalEnablement.content = content;
   }-*/;

   public final native void setStatus(String enabled) /*-{
      this.globalEnablement.status = enabled;
   }-*/;
}
