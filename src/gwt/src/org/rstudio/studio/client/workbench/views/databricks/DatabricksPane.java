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

import org.rstudio.core.client.Debug;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.HandlerRegistrations;
import org.rstudio.core.client.HtmlMessageListener;
import org.rstudio.core.client.JsArrayUtil;
import org.rstudio.core.client.widget.InfoBar;
import org.rstudio.core.client.widget.MessageDialog;
import org.rstudio.core.client.widget.Operation;
import org.rstudio.core.client.widget.ProgressIndicator;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.core.client.widget.RStudioThemedFrame;
import org.rstudio.studio.client.RStudioGinjector;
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

      // Set up missing dependencies warning bar, which will be shown if the
      // user declines to install the dependencies
      infoBar_ = new InfoBar(InfoBar.WARNING);
      infoBar_.setTextWithAction(
         constants_.databricksPaneDependenciesNotInstalled(),
         constants_.databricksPaneInstallDependencies(),
         () -> initDatabricksPane());
      infoBar_.getElement().setId(ElementIds.DATABRICKS_DEPENDENCIES_WARNING_BAR);
      infoBar_.setVisible(false);
      add(infoBar_);

      initDatabricksPane();
   }

   /**
    * Initialize the Databricks pane and ensure that the dependencies are installed.
    * The user will be prompted to install the dependencies if they are not installed.
    * If the user declines to install the dependencies, an info bar will be displayed
    * and the Databricks pane will not be initialized.
    */
   protected void initDatabricksPane()
   {
      dependencies_.withDatabricks(
         () -> {
            remove(infoBar_);
            ensureWidget();
            initializeMessageListeners(frame_.getWindow(), DatabricksMessageMethod.DATABRICKS_RPC_PREFIX);
            setConnectionsChangedHandler();
            setThemeChangedHandler();
         },
         () -> {
            infoBar_.setVisible(true);
         }
      );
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

   private void createConnection(DatabricksNewConnectionRequestParams params)
   {
      // [depends on sparklyr/pysparklyr]
      // TODO: update the mininum version for sparklyr/pysparklyr in src/cpp/session/resources/dependencies/r-packages.json.
      //   - ensure the minimum version of sparklyr/pysparklyr is where the connection snippet is available
      boolean dependenciesSatisfied = dependencies_.dependenciesSatisfied("databricks_connect");

      if (dependenciesSatisfied)
      {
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
            }
         });
      }
      else
      {
         dependencies_.withDatabricksConnect(
            () ->
            {
               globalDisplay_.showYesNoMessage(
                  GlobalDisplay.MSG_QUESTION,
                  constants_.databricksRestartRSession(),
                  constants_.databricksRestartRSessionDetail(),
                  () -> commands_.restartR().execute(),
                  true);
            },
            () ->
            {
               globalDisplay_.showErrorMessage(
                  constants_.databricksConnectDependenciesNotInstalled(),
                  constants_.databricksConnectDependenciesNotInstalledDetail()
               );
            }
         );
      }
   }

   private void initConnections(String id)
   {
      server_.getDatabricksAuthenticationState(new ServerRequestCallback<DatabricksAuthenticationState>()
      {
         @Override
         public void onResponseReceived(DatabricksAuthenticationState response)
         {
            DatabricksInitResponseParams initParams = DatabricksInitResponseParams.create();
            initParams.setStateControls("enabled");
            initParams.setConnections("enabled");

            if (response.hasHost() && (response.getOAuthConfigured() || response.hasToken()))
            {
               initParams.setStatus(true);
               initParams.setContent("");
            }
            else if (response.getOAuthConfigured() && !response.hasHost())
            {
               initParams.setStatus(false);
               initParams.setContent(constants_.databricksMissingOAuth());
            }
            else if (!response.getOAuthConfigured()
             && (!response.hasHost() || !response.hasToken()))
            {
               initParams.setStatus(false);
               initParams.setContent(constants_.databricksMissingAuthentication());
            }
            postMessage(
               frame_.getWindow(),
               GWT.getHostPageBaseURL(),
               DatabricksUiRpcMessage.createResponse(initParams, id)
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
            initConnections(id);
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
            createConnection(message.getParams().cast());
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
      requestSource.postMessage(params, origin);
   }-*/;

   private final DatabricksServerOperations server_;
   private final DatabricksUIPrefs uiPrefs_;
   private final HandlerRegistrations registrations_ = new HandlerRegistrations();
   private boolean themeHandlerInitialized_ = false;
   private boolean connectionsHandlerInitialized_ = false;
   private final EventBus eventBus_;
   private final GlobalDisplay globalDisplay_;
   private final InfoBar infoBar_;
   private final Commands commands_;
   private final DependencyManager dependencies_;
   private RStudioThemedFrame frame_;
   private HtmlMessageListener htmlMessageListener_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
