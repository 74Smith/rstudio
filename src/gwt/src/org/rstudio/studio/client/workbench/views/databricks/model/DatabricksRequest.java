/*
 * DatabricksRequest.java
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

package org.rstudio.studio.client.workbench.views.databricks.model;

import com.google.gwt.core.client.JavaScriptObject;

public class DatabricksRequest extends JavaScriptObject {
    protected DatabricksRequest()
    {
    }

    public static native final DatabricksRequest create(
                                                    String apiPath,
                                                    String apiType,
                                                    String params) /*-{
        var ex = new Object();
        ex.apiPath = apiPath;
        ex.apiType = apiType;
        ex.params = params;
        return ex;
    }-*/;

    public static native final DatabricksRequest create(JavaScriptObject obj) /*-{
        var ex = new Object();
        ex.apiPath = obj ? obj.apiPath : '';
        ex.apiType = obj ? obj.apiType : 'GET';
        ex.params = obj ? obj.params : '{}';
        return ex;
    }-*/;

    public final native String getApiPath() /*-{
        return this.apiPath;
    }-*/;

    public final native String getApiType() /*-{
        return this.apiType;
    }-*/;

    public final native String getParams() /*-{
        return this.params;
    }-*/;
}
