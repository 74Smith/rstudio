/*
 * DatabricksPane.java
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

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import com.google.gwt.core.client.JsonUtils;

import org.rstudio.core.client.CommandWithArg;
import org.rstudio.core.client.Debug;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.HandlerRegistrations;
import org.rstudio.core.client.HtmlMessageListener;
import org.rstudio.core.client.JsArrayUtil;
import org.rstudio.core.client.widget.MessageDialog;
import org.rstudio.core.client.widget.Operation;
import org.rstudio.core.client.widget.ProgressIndicator;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.core.client.widget.RStudioThemedFrame;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.AutoGlassPanel;
import org.rstudio.studio.client.common.DelayedProgressRequestCallback;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.dependencies.DependencyManager;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.ui.WorkbenchPane;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksUiRpcMessage;
import org.rstudio.studio.client.workbench.views.connections.events.ActiveConnectionsChangedEvent;
import org.rstudio.studio.client.workbench.views.connections.events.PerformConnectionEvent;
import org.rstudio.studio.client.workbench.views.connections.model.Connection;
import org.rstudio.studio.client.workbench.views.connections.model.ConnectionOptions;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionContext;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksCurrentConnectionsParams;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksDialogRequestParams;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksDialogResponseParams;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksInitResponseParams;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksNewConnectionRequestParams;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksThemeParams;
import org.rstudio.studio.client.workbench.views.databricks.model.*;
import org.rstudio.studio.client.workbench.views.databricks.theme.DatabricksTheme;
import org.rstudio.studio.client.workbench.views.databricks.theme.DatabricksThemeCreator;
import org.rstudio.studio.client.workbench.views.databricks.theme.DatabricksUIPrefs;
import org.rstudio.studio.client.workbench.views.source.editors.text.events.EditorThemeChangedEvent;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;

public class DatabricksPane extends WorkbenchPane
                            implements DatabricksPresenter.Display
{
   @Inject
   public DatabricksPane(DatabricksServerOperations server,
                         EventBus eventBus,
                         GlobalDisplay globalDisplay,
                         DependencyManager dependencies,
                         Commands commands)
   {
      super(constants_.databricksTitle());

      server_ = server;
      eventBus_ = eventBus;
      globalDisplay_ = globalDisplay;
      commands_ = commands;
      uiPrefs_ = new DatabricksUIPrefs();
      dependencies_ = dependencies;

      initDatabricksPane();
   }

   /**
    * Initialize the Databricks pane.
    */
   protected void initDatabricksPane()
   {
      ensureWidget();
      initializeMessageListeners(frame_.getWindow(), DatabricksMessageMethod.DATABRICKS_RPC_PREFIX);
      setConnectionsChangedHandler();
      setThemeChangedHandler();
   }

   @Override
   protected Widget createMainWidget()
   {
      frame_ = new RStudioThemedFrame(
         constants_.databricksTitle(),
         null,
         null,
         null,
         false,
         true);
      
      frame_.setSize("100%", "100%");
      frame_.getElement().setId(ElementIds.DATABRICKS_FRAME);
      frame_.setUrl("js/databricks/index.html");
      return new AutoGlassPanel(frame_);
   }

   private void setConnectionsChangedHandler()
   {
      if (!connectionsHandlerInitialized_)
      {
         connectionsHandlerInitialized_ = true;
         registrations_.add(eventBus_.addHandler(ActiveConnectionsChangedEvent.TYPE,
            (ActiveConnectionsChangedEvent event) -> syncConnections("", true)
         ));
      }
   }

   private void setThemeChangedHandler()
   {
      if (!themeHandlerInitialized_)
      {
         themeHandlerInitialized_ = true;
         registrations_.add(eventBus_.addHandler(EditorThemeChangedEvent.TYPE, 
            (EditorThemeChangedEvent event) -> syncTheme("")
         ));
      }
   }

   /**
    * Set the selected cluster ID to create a new connection for and
    * create the new connection.
    * @param id the id of the message to send back to the Databricks UI
    * @param params the parameters for the new connection
    */
   private void newConnection(String id, DatabricksNewConnectionRequestParams params)
   {
      server_.setDatabricksSelectedClusterId(
         params.getClusterId(), new ServerRequestCallback<Void>()
         {
            @Override
            public void onResponseReceived(Void response)
            {
               createConnection(params, new Command()
               {
                  /**
                   * Send a response back to the Databricks UI after the user action is complete,
                   * so that the Databricks UI can re-enable the New Connection button.
                   */
                  @Override
                  public void execute()
                  {
                     postMessage(
                        frame_.getWindow(),
                        GWT.getHostPageBaseURL(),
                        DatabricksUiRpcMessage.createResponse(DatabricksUiRpcMessage.create(), id)
                     );
                  }
               });
            }

            @Override
            public void onError(ServerError error)
            {
               Debug.logError(error);
               postMessage(
                  frame_.getWindow(),
                  GWT.getHostPageBaseURL(),
                  DatabricksUiRpcMessage.createResponse(DatabricksUiRpcMessage.create(), id)
               );
            }
         }
      );
   }

   /**
    * Create a new connection to a Databricks cluster.
    * @param params the parameters for the new connection
    * @param actionComplete the command to execute after the user action is complete
    */
   private void createConnection(DatabricksNewConnectionRequestParams params, Command actionComplete)
   {
      dependencies_.dependenciesSatisfied("databricks_connect", new CommandWithArg<Boolean>()
      {
         @Override
         public void execute(Boolean satisfied) {
            if (satisfied) {
               if (rSessionRestartNeeded_) {
                  // We still need to restart the R session before creating the connection
                  promptToRestartRSession(actionComplete);
                  return;
               }
               server_.getNewConnectionContextDatabricks(
                  new DelayedProgressRequestCallback<NewConnectionContext>(constants_.databricksPreparingConnectionInfo())
               {
                  @Override
                  protected void onSuccess(final NewConnectionContext context)
                  {
                     DatabricksConnectionDialog dialog = new DatabricksConnectionDialog(
                        params,
                        context,
                        new ProgressOperationWithInput<ConnectionOptions>()
                        {
                           @Override
                           public void execute(ConnectionOptions result,
                                             ProgressIndicator indicator)
                           {
                              indicator.onCompleted();

                              eventBus_.fireEvent(new PerformConnectionEvent(
                                 result.getConnectVia(),
                                 result.getConnectCode())
                              );

                              actionComplete.execute();
                           }
                        },
                        new Operation()
                        {
                           @Override
                           public void execute() {
                              actionComplete.execute();
                           }
                        }
                     );
                     dialog.showModal();
                  }

                  @Override
                  public void onError(ServerError error)
                  {
                     Debug.logError(error);
                     globalDisplay_.showErrorMessage(constants_.databricksFailedToCreateConnectionDialog(), error.getMessage());
                     actionComplete.execute();
                  }
               });
            }
            else
            {
               dependencies_.withDatabricksConnect(
                  () ->
                  {
                     promptToRestartRSession(actionComplete);
                  },
                  () ->
                  {
                     globalDisplay_.showErrorMessage(
                        constants_.databricksConnectDependenciesNotInstalled(),
                        constants_.databricksConnectDependenciesNotInstalledDetail()
                     );
                     actionComplete.execute();
                  }
               );
            }
         }
      });
   }

   private void promptToRestartRSession(Command actionComplete) {
      globalDisplay_.showYesNoMessage(
         GlobalDisplay.MSG_QUESTION,
         constants_.databricksRestartRSession(),
         constants_.databricksRestartRSessionDetail(),
         false,
         () ->
         {
            // User accepted to restart R session
            // Re-enable the New Connections button after R is restarted
            commands_.restartR().execute();
            actionComplete.execute();
            rSessionRestartNeeded_ = false;
         },
         () ->
         {
            // User declined to restart R session
            rSessionRestartNeeded_ = true;
            actionComplete.execute();
         },
         true);
   }

   private void syncInit(String id, DatabricksInitResponseParams initParams)
   {
      server_.getDatabricksAuthenticationState(new ServerRequestCallback<DatabricksAuthenticationState>()
      {
         @Override
         public void onResponseReceived(DatabricksAuthenticationState response)
         {
            if (response.hasHost() && (response.getOAuthConfigured() || response.hasToken()))
            {
               initParams.setStatus(DatabricksFeatureFlag.ENABLED);
               initParams.setContent("");
            }
            else if (response.getOAuthConfigured() && !response.hasHost())
            {
               initParams.setStatus(DatabricksFeatureFlag.DISABLED);
               initParams.setContent(constants_.databricksMissingOAuth());
            }
            else if (!response.getOAuthConfigured()
             && (!response.hasHost() || !response.hasToken()))
            {
               initParams.setStatus(DatabricksFeatureFlag.DISABLED);
               initParams.setContent(constants_.databricksMissingAuthentication());
            }

            DatabricksUiRpcMessage initMessage = id.equals("")
               ? DatabricksUiRpcMessage.createRequest(DatabricksMessageMethod.INIT, initParams, "")
               : DatabricksUiRpcMessage.createResponse(initParams, id);

            postMessage(
               frame_.getWindow(),
               GWT.getHostPageBaseURL(),
               initMessage
            );
         }

         @Override
         public void onError(ServerError error)
         {
            Debug.logError(error);
         }
      });
   }

   /**
    * Retrieve the current connections from the server and send the corresponding
    * Databricks cluster IDs to the Databricks UI.
    * @param id the id of the message to send back to the Databricks UI
    * @param activeConnectionsOnly whether to only retrieve active connections (i.e. the
    *                              connection is active in the Connections Pane)
    */
   private void syncConnections(String id, boolean activeConnectionsOnly)
   {
      server_.getDatabricksConnections(activeConnectionsOnly, new ServerRequestCallback<JsArray<Connection>>()
      {
         @Override
         public void onResponseReceived(JsArray<Connection> response)
         {
            // Extract the cluster IDs from the connections
            ArrayList<Connection> connectionsList = JsArrayUtil.toArrayList(response);
            JsArrayString clusterIds = JavaScriptObject.createArray().cast();
            connectionsList.forEach((connection) ->
            {
               String clusterId = connection.getClusterId();
               if (clusterId != null && !clusterId.trim().isEmpty())
               {
                  clusterIds.push(clusterId);
               }
            });

            DatabricksCurrentConnectionsParams connections = DatabricksCurrentConnectionsParams.create();
            connections.setClusterIds(clusterIds);
            DatabricksUiRpcMessage connectionsMessage = id.equals("")
               ? DatabricksUiRpcMessage.createRequest(DatabricksMessageMethod.CURRENT_CONNECTIONS, connections, "")
               : DatabricksUiRpcMessage.createResponse(connections, id);

               postMessage(
               frame_.getWindow(),
               GWT.getHostPageBaseURL(),
               connectionsMessage
            );
         }

         @Override
         public void onError(ServerError error)
         {
            Debug.logError(error);
         }
      });
   }

   private void syncTheme(String id)
   {
      DatabricksThemeParams themeParams = DatabricksThemeParams.create();
      DatabricksTheme databricksTheme = DatabricksThemeCreator.create(uiPrefs_);
      themeParams.setTheme(databricksTheme);
      JavaScriptObject theme = themeParams.getTheme();

      DatabricksUiRpcMessage themeMessage = id.equals("")
         ? DatabricksUiRpcMessage.createRequest(DatabricksMessageMethod.THEME, theme, "")
         : DatabricksUiRpcMessage.createResponse(theme, id);
      
      postMessage(
         frame_.getWindow(),
         GWT.getHostPageBaseURL(),
         themeMessage
      );
   }

   private native void initializeMessageListeners(JavaScriptObject frameWindow, String rpcPrefix) /*-{
      var self = this;
      var callback = $entry(function(event) {
         // console.log("[ide] message received:\n" + JSON.stringify(event.data));
         var eventMethod = event.data.method;
         if (eventMethod && !eventMethod.startsWith(rpcPrefix)) {
            console.error("[ide] databricks prefix missing: " + event.data.method + " does not start with " + rpcPrefix);
            return;
         }

         if (event.data.jsonrpc == null || event.data.jsonrpc !== "2.0") {
            console.error("[ide] jsonrpc = " + event.data.jsonrpc + " is not supported");
            return;
         }

         if (!eventMethod) {
            return;
         }

         self.@org.rstudio.studio.client.workbench.views.databricks.DatabricksPane::onMessage(*)(
            event.data
         );
      });
      $wnd.addEventListener('message', callback);
   }-*/;

   private void onMessage(DatabricksUiRpcMessage message)
   {
      String method = message.getMethod();
      String id = message.getId();
      String origin = GWT.getHostPageBaseURL();

      switch (method) {
         case DatabricksMessageMethod.INIT:
            syncInit(id, DatabricksInitResponseParams.getDefault());
            return;
         case DatabricksMessageMethod.THEME:
            syncTheme(id);
            return;
         case DatabricksMessageMethod.DIALOG:
            DatabricksDialogRequestParams params = message.getParams().cast();
            String[] buttonActions = params.getActions();
            List<Operation> buttonOperations = new ArrayList<>(buttonActions.length);

            for (String buttonAction : buttonActions)
            {
               buttonOperations.add(new Operation() {
                  @Override
                  public void execute() {
                     DatabricksDialogResponseParams responseParams = DatabricksDialogResponseParams.create();
                     responseParams.setAction(buttonAction);
                     postMessage(
                        frame_.getWindow(),
                        origin,
                        DatabricksUiRpcMessage.createResponse(
                           responseParams,
                           id
                        )
                     );
                  }
               });
            }                           

            List<String> buttonActionsIds = Arrays.asList(buttonActions);
            buttonActionsIds.forEach((buttonAction) -> {
               buttonAction = "databricks-ui-dialog-" + buttonAction;
            });

            // TODO: this doesn't support user text input into the dialog
            // TODO: expand dialog handling to use globalDisplay_.promptForTextWithOption()
            //       if `input = true` in the dialog request params
            globalDisplay_.showGenericDialog(
               MessageDialog.QUESTION,
               params.getTitle(),
               params.getMessage(),
               Arrays.asList(buttonActions),
               buttonActionsIds,
               buttonOperations,
               0
            );
            return;
         case DatabricksMessageMethod.NEW_CONNECTION:
            newConnection(id, message.getParams().cast());
            return;
         case DatabricksMessageMethod.CURRENT_CONNECTIONS:
            syncConnections(id, true);
            return;
         /**
          * Databricks API Proxy Requests below
          */
         case DatabricksMessageMethod.LIST_CLUSTERS:
            // https://docs.databricks.com/api/workspace/clusters/list
            DatabricksRequest req = DatabricksRequest.create("api/2.0/clusters/list", "GET", "{}");
            server_.performDatabricksRequest(req,
                    new DatabricksRequestCallback(frame_.getWindow(), origin, id));
            return;
         case DatabricksMessageMethod.START_CLUSTER:
            // https://docs.databricks.com/api/workspace/clusters/start
            req = DatabricksRequest.create("api/2.0/clusters/start", "POST", JsonUtils.stringify(message.getParams()));
            server_.performDatabricksRequest(req,
                    new DatabricksRequestCallback(frame_.getWindow(), origin, id));
            return;
         case DatabricksMessageMethod.STOP_CLUSTER:
            // https://docs.databricks.com/api/workspace/clusters/delete (delete means stop)
            req = DatabricksRequest.create("api/2.0/clusters/delete", "POST", JsonUtils.stringify(message.getParams()));
            server_.performDatabricksRequest(req,
                    new DatabricksRequestCallback(frame_.getWindow(), origin, id));
            return;
         case DatabricksMessageMethod.GET_POLICY:
            // https://docs.databricks.com/api/workspace/clusterpolicies/get
            req = DatabricksRequest.create("api/2.0/policies/clusters/get", "GET", JsonUtils.stringify(message.getParams()));
            server_.performDatabricksRequest(req,
                    new DatabricksRequestCallback(frame_.getWindow(), origin, id));
            return;
         case DatabricksMessageMethod.LIST_POLICIES:
            // https://docs.databricks.com/api/workspace/clusterpolicies/list
            req = DatabricksRequest.create("api/2.0/policies/clusters/list", "GET", "{}");
            server_.performDatabricksRequest(req,
                    new DatabricksRequestCallback(frame_.getWindow(), origin, id));
            return;
         case DatabricksMessageMethod.LIST_SPARK_VERSIONS:
            // https://docs.databricks.com/api/workspace/clusters/sparkversions
            req = DatabricksRequest.create("api/2.0/clusters/spark-versions", "GET", "{}");
            server_.performDatabricksRequest(req,
                    new DatabricksRequestCallback(frame_.getWindow(), origin, id));
            return;
         default:
            break;
      }
   }

   public native static void postMessage(JavaScriptObject requestSource, String origin, JavaScriptObject params) /*-{
      // console.log("[ide] postMessage:\n" + JSON.stringify(params));
      requestSource.postMessage(params, origin);
   }-*/;

   private final DatabricksServerOperations server_;
   private final DatabricksUIPrefs uiPrefs_;
   private final HandlerRegistrations registrations_ = new HandlerRegistrations();
   private boolean themeHandlerInitialized_ = false;
   private boolean connectionsHandlerInitialized_ = false;
   private boolean rSessionRestartNeeded_ = false;
   private final EventBus eventBus_;
   private final GlobalDisplay globalDisplay_;
   private final Commands commands_;
   private final DependencyManager dependencies_;
   private RStudioThemedFrame frame_;
   private HtmlMessageListener htmlMessageListener_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
