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

import org.rstudio.core.client.Debug;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.HtmlMessageListener;
import org.rstudio.core.client.dom.WindowEx;
import org.rstudio.core.client.widget.MessageDialog;
import org.rstudio.core.client.widget.Operation;
import org.rstudio.core.client.widget.RStudioThemedFrame;
import org.rstudio.studio.client.common.AutoGlassPanel;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;
import org.rstudio.studio.client.workbench.ui.WorkbenchPane;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksUiRpcMessage;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksDialogRequestParams;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksThemeResponseParams;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksMessageMethod;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;

public class DatabricksPane extends WorkbenchPane
                            implements DatabricksPresenter.Display

{
   @Inject
   public DatabricksPane(GlobalDisplay globalDisplay,
                         Commands commands,
                         UserPrefs userPrefs)
   {
      super(constants_.databricksTitle());

      globalDisplay_ = globalDisplay;
      commands_ = commands;
      userPrefs_ = userPrefs;

      ensureWidget();
      initializeMessageListeners(frame_.getWindow(), DatabricksMessageMethod.DATABRICKS_RPC_PREFIX);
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
      frame_.setStylePrimaryName("rstudio-HelpFrame"); // maybe create rstudio-DatabricksFrame?
      ElementIds.assignElementId(frame_.getElement(), ElementIds.DATABRICKS_FRAME);
      frame_.setUrl("js/databricks/index.html");
      return new AutoGlassPanel(frame_);
   }

   private native void initializeMessageListeners(JavaScriptObject frameWindow, String rpcPrefix) /*-{
      var self = this;
      var callback = $entry(function(event) {
         console.log("[ide] message received: " + JSON.stringify(event.data));

         var eventMethod = event.data.method;
         if (eventMethod && !eventMethod.startsWith(rpcPrefix)) {
            console.log("[ide] databricks prefix missing: " + event.data.method + " does not start with " + rpcPrefix);
            return;
         }

         if (event.data.jsonrpc == null || event.data.jsonrpc !== "2.0") {
            console.log("[ide] jsonrpc = " + event.data.jsonrpc + " is not supported");
            return;
         }

         self.@org.rstudio.studio.client.workbench.views.databricks.DatabricksPane::onMessage(*)(
            event.data
         );
      });
      $wnd.addEventListener('message', callback);
   }-*/;

   // want to use DatabricksUiRpcMessage as the type but it's parameterized
   // how to pass the type based on the message method as the parameter?
   private void onMessage(DatabricksUiRpcMessage message)
   {
      String method = message.getMethod();
      String id = message.getId();
      String origin = GWT.getHostPageBaseURL();

      Debug.log("DatabricksPane.onMessage: method = " + method);
      // TODO: clean up handling and separate handling for each method
      switch (method) {
         case DatabricksMessageMethod.INIT:
            // TODO - get theme from user prefs
            // For now, we set the theme here
            DatabricksThemeResponseParams databricksThemeParams = DatabricksThemeResponseParams.create();
            databricksThemeParams.setTheme();

            postMessage(
               frame_.getWindow(),
               origin,
               DatabricksUiRpcMessage.create(
                  DatabricksMessageMethod.THEME,
                  databricksThemeParams.getTheme(),
                  id
               )
            );
            return;
         case DatabricksMessageMethod.DIALOG:
            DatabricksDialogRequestParams params = message.getParams().cast();
            // get data.params and show dialog
            // extract title, message, actions and input from params
            // use the extracted info to populate the dialog
            // show the dialog and wait for response
            // depending on response, send a response back to databricks
            Debug.log("params: " + params);

            List<Operation> buttonOperations = new ArrayList<>();
            buttonOperations.add(new Operation() {
               @Override
               public void execute() {
                  Debug.log("yes operation");
                  // postMessage(
                  //    frame_.getWindow(),
                  //    origin,
                  //    DatabricksMessageData.createData(
                  //       DatabricksMessageMethod.DIALOG,
                  //       _databricksThemeData.getTheme(), // create response with yesOperation result
                  //       id
                  //    )
                  // );
               }
            });
            buttonOperations.add(new Operation() {
               @Override
               public void execute() {
                  Debug.log("no operation");
                  // postMessage(
                  //    frame_.getWindow(),
                  //    origin,
                  //    DatabricksMessageData.createData(
                  //       DatabricksMessageMethod.DIALOG,
                  //       _databricksThemeData.getTheme(), // create response with noOperation result
                  //       id
                  //    )
                  // );
               }
            });

            globalDisplay_.showGenericDialog(
               MessageDialog.QUESTION,
               params.getTitle(),
               params.getMessage(),
               Arrays.asList(params.getActions()),
               Arrays.asList(params.getActions()),
               buttonOperations,
               0
            );
            return;
         default:
            Debug.log("DatabricksPane.onMessage: unknown method: " + method);
            break;
      }         
   }

   private native static void postMessage(JavaScriptObject requestSource, String origin, JavaScriptObject params) /*-{
      console.log("[ide] postMessage: " + JSON.stringify(params));
      requestSource.postMessage(params, origin);
   }-*/;

   private GlobalDisplay globalDisplay_;
   private final Commands commands_;
   private UserPrefs userPrefs_;
   private RStudioThemedFrame frame_;
   private HtmlMessageListener htmlMessageListener_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
