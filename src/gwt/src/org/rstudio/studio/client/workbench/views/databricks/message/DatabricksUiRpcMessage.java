/*
 * DatabricksUiRpcMessage.java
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

public class DatabricksUiRpcMessage extends JavaScriptObject {
    protected DatabricksUiRpcMessage() {}

    /**
     * Create a DatabricksUiRpcMessage request object
     * @param method The request or response method. See DatabricksMessageMethod.java
     * @param params The data to send as part of the request
     * @param id The ID of the request or response
     * @return
     */
    public static DatabricksUiRpcMessage createRequest(String method, JavaScriptObject params, String id) {
        DatabricksUiRpcMessage data = create();
        data.setMethod(method);
        data.setParams(params);
        data.setId(id);
        data.setJsonrpc("2.0"); // Should always be "2.0"
        return data;
    }

    /**
     * Create a DatabricksUiRpcMessage response object
     * @param result The data to send as part of the response
     * @param id The ID of the request or response
     * @return
     */
    public static DatabricksUiRpcMessage createResponse(JavaScriptObject result, String id) {
        DatabricksUiRpcMessage data = create();
        data.setResult(result);
        data.setId(id);
        data.setJsonrpc("2.0"); // Should always be "2.0"
        return data;
    }

    public static native DatabricksUiRpcMessage create() /*-{
        return {};
    }-*/;

    public final native void setMethod(String method) /*-{
        this.method = method;
    }-*/;

    public final native String getMethod() /*-{
        return this.method;
    }-*/;

    public final native void setResult(JavaScriptObject result) /*-{
        this.result = result;
    }-*/;

    public final native JavaScriptObject getResult() /*-{
        return this.result;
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
