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
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksMessageData;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksMessageMethod;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksThemeResponse;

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
      _databricksThemeData = new DatabricksThemeResponse();
      _databricksThemeData.setTheme();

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

         self.@org.rstudio.studio.client.workbench.views.databricks.DatabricksPane::onMessage(*)(
            event.data,
            event.source
         );
      });
      $wnd.addEventListener('message', callback);
   }-*/;

   private void onMessage(DatabricksMessageData data, WindowEx source)
   {
      // TODO: clean up handling and separate handling for each method
      String method = data.getMethod();
      String id = data.getId();
      String origin = GWT.getHostPageBaseURL();
      Debug.log("DatabricksPane.onMessage: method = " + method);
      switch (method) {
         case DatabricksMessageMethod.INIT:
            postMessage(
               frame_.getWindow(),
               origin,
               DatabricksMessageData.createData(
                  DatabricksMessageMethod.THEME,
                  _databricksThemeData.getTheme(),
                  id
               )
            );
            return;
         case DatabricksMessageMethod.DIALOG:
            // get data.params and show dialog
            // extract title, message, actions and input from params
            // use the extracted info to populate the dialog
            // show the dialog and wait for response
            // depending on response, send a response back to databricks
            Debug.log("params: " + data.getParams());
            globalDisplay_.showYesNoMessage(
               MessageDialog.QUESTION,
               "caption",
               "",
               false,
               new Operation() {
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
               },
               new Operation() {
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
               },
               false
            );
            return;
         default:
            Debug.log("DatabricksPane.onMessage: unknown method: " + method);
            break;
      }         
   }

   private native static void postMessage(JavaScriptObject requestSource, String origin, JavaScriptObject data) /*-{
      console.log("[ide] postMessage: " + JSON.stringify(data));
      requestSource.postMessage(data, origin);
   }-*/;

   private GlobalDisplay globalDisplay_;
   private final Commands commands_;
   private UserPrefs userPrefs_;
   private RStudioThemedFrame frame_;
   private HtmlMessageListener htmlMessageListener_;
   private DatabricksThemeResponse _databricksThemeData;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
