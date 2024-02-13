/*
 * DatabricksRequestCallback.java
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

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsonUtils;
import org.rstudio.core.client.Debug;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.views.databricks.DatabricksConstants;
import org.rstudio.studio.client.workbench.views.databricks.DatabricksPane;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksInitResponseParams;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksUiRpcMessage;

public class DatabricksRequestCallback extends ServerRequestCallback<DatabricksResponse>
{
    private final String origin;
    private final String id;
    private JavaScriptObject requestSource;

    public DatabricksRequestCallback(JavaScriptObject requestSource, String origin, String id)
    {
        this.requestSource = requestSource;
        this.origin = origin;
        this.id = id;
    }

    @Override
    public void onResponseReceived(DatabricksResponse response)
    {
        JavaScriptObject result = null;
        if (response == null)
        {
            // Response is empty. This means that auth info is missing.
            DatabricksInitResponseParams initParams = DatabricksInitResponseParams.getDefault();
            initParams.setStatus(DatabricksFeatureFlag.DISABLED);
            initParams.setContent(constants_.databricksMissingAuthentication());
            DatabricksPane.postMessage(
                requestSource,
                origin,
                DatabricksUiRpcMessage.createRequest(DatabricksMessageMethod.INIT, initParams, "")
            );
        }
        else
        {
            if (response.statusCode == 403)
            {
                // Disable the Databricks Pane and show an error message
                DatabricksInitResponseParams initParams = DatabricksInitResponseParams.getDefault();
                initParams.setStatus(DatabricksFeatureFlag.DISABLED);
                initParams.setContent(constants_.databricksInvalidToken());
                DatabricksPane.postMessage(
                    requestSource,
                    origin,
                    DatabricksUiRpcMessage.createRequest(DatabricksMessageMethod.INIT, initParams, "")
                );
            }
            else if (response.statusCode == 200)
            {
                // Enable the Databricks Pane
                DatabricksPane.postMessage(
                    requestSource,
                    origin,
                    DatabricksUiRpcMessage.createRequest(DatabricksMessageMethod.INIT, DatabricksInitResponseParams.getDefault(), "")
                );
            }

            try
            {
                result = JsonUtils.safeEval(response.response);
            }
            catch (IllegalArgumentException e)
            {
                // The response is not valid JSON. It is probably an HTML error message from the server.
                Debug.log(response.response);
            }
        }
        DatabricksPane.postMessage(
            requestSource,
            origin,
            DatabricksUiRpcMessage.createResponse(result, id)
        );
    }

    @Override
    public void onError(ServerError error)
    {
        Debug.logError(error);
    }

    private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
