package org.rstudio.studio.client.workbench.views.databricks.model;

import com.google.gwt.core.client.JavaScriptObject;

public class DatabricksAuthenticationState extends JavaScriptObject {
    protected DatabricksAuthenticationState() {
    }

    public final native boolean hasHost() /*-{
        return this.hasHost;
    }-*/;

    public final native boolean hasToken() /*-{
        return this.hasToken;
    }-*/;

    public final native boolean getOAuthConfigured() /*-{
        return this.isOAuthConfigured;
    }-*/;

    public final native String getUsername() /*-{
        return this.userName;
    }-*/;
}
