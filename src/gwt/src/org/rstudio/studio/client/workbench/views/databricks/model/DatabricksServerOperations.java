/*
 * DatabricksServerOperations.java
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

import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.views.connections.model.Connection;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionContext;

import com.google.gwt.core.client.JsArray;

public interface DatabricksServerOperations
{
    void performDatabricksRequest(DatabricksRequest dro, ServerRequestCallback<DatabricksResponse> requestCallback);
    void getDatabricksConnections(boolean activeConnectionsOnly, ServerRequestCallback<JsArray<Connection>> callback);
    void getNewConnectionContextDatabricks(ServerRequestCallback<NewConnectionContext> callback);
    void getDatabricksAuthenticationState(ServerRequestCallback<DatabricksAuthenticationState> callback);
    void setDatabricksSelectedClusterId(String clusterId, ServerRequestCallback<Void> callback);
}
