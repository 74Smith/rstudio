/*
 * DatabricksMessageEventData.java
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

public class DatabricksMessageData extends JavaScriptObject {
    protected DatabricksMessageData() {}

    public static DatabricksMessageData createData(String method, JavaScriptObject params, String id) {
        DatabricksMessageData data = create();
        data.setMethod(method);
        data.setParams(params);
        data.setId(id);
        data.setJsonrpc("2.0");
        return data;
    }

    public static native DatabricksMessageData create() /*-{
        return {};
    }-*/;

    public final native void setMethod(String method) /*-{
        this.method = method;
    }-*/;

    public final native String getMethod() /*-{
        return this.method;
    }-*/;

    public final native void setParams(JavaScriptObject params) /*-{
        this.params = params;
    }-*/;

    public final native JavaScriptObject getParams() /*-{
        return this.params;
    }-*/;

    public final native void setId(String id) /*-{
        this.id = id;
    }-*/;

    public final native String getId() /*-{
        return this.id;
    }-*/;

    public final native void setJsonrpc(String jsonrpc) /*-{
        this.jsonrpc = jsonrpc;
    }-*/;

    public final native String getJsonrpc() /*-{
        return this.jsonrpc;
    }-*/;
}
