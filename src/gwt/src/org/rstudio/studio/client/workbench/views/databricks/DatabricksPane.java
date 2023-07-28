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
import org.rstudio.core.client.widget.RStudioThemedFrame;
import org.rstudio.studio.client.common.AutoGlassPanel;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;
import org.rstudio.studio.client.workbench.ui.WorkbenchPane;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksMessageEventData;
import org.rstudio.studio.client.workbench.views.databricks.message.DatabricksThemeData;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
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
      initializeMessageListeners(frame_.getWindow(), DATABRICKS_UI_URL, DATABRICKS_RPC_PREFIX);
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
      frame_.setUrl(DATABRICKS_UI_URL);
      return new AutoGlassPanel(frame_);
   }

   private native void initializeMessageListeners(JavaScriptObject frameWindow, String origin, String rpcPrefix) /*-{
      var self = this;
      var callback = $entry(function(event) {
         console.log("[ide] message received: " + JSON.stringify(event.data));

         if (event.origin !== origin) {
            console.log("[ide] origin mismatch: " + event.origin + " != " + origin);
            return;
         }

         var eventMethod = event.data.method;
         if (eventMethod && !eventMethod.startsWith(rpcPrefix)) {
            console.log("[ide] databricks prefix missing: " + event.data.method + " does not start with " + rpcPrefix);
            return;
         }

         self.@org.rstudio.studio.client.workbench.views.databricks.DatabricksPane::onMessage(*)(
            event.data,
            event.source,
            event.origin
         );
      });
      $wnd.addEventListener('message', callback);
   }-*/;

   private void onMessage(DatabricksMessageEventData data, WindowEx source, String origin)
   {
      // TODO: clean up handling and separate handling for each method
      Debug.log("DatabricksPane.onMessage: method: " + data.getMethod(true, DATABRICKS_RPC_PREFIX));
      String method = data.getMethod(true, DATABRICKS_RPC_PREFIX);
      if (method.equals("theme")) {
         DatabricksThemeData themeData = new DatabricksThemeData();
         themeData.setTheme();
         postMessage(frame_.getWindow(), DATABRICKS_UI_URL, themeData.getTheme());
      } else {
         Debug.log("DatabricksPane.onMessage: unknown method: " + method);
      }
   }

   private native static void postMessage(JavaScriptObject requestSource, String origin, JavaScriptObject data) /*-{
      requestSource.postMessage(data, origin);
   }-*/;

   public interface Styles extends CssResource
   {
      String databricks();
   }

   public interface Resources extends ClientBundle
   {
      @Source("DatabricksPane.css")
      Styles styles();
   }

   private static final Resources RES = GWT.create(Resources.class);
   static { RES.styles().ensureInjected(); }

   private final String DATABRICKS_UI_URL = "http://127.0.0.1:3003";
   private final String DATABRICKS_RPC_PREFIX = "databricks-ui-";
   private GlobalDisplay globalDisplay_;
   private final Commands commands_;
   private UserPrefs userPrefs_;
   private RStudioThemedFrame frame_;
   private HtmlMessageListener htmlMessageListener_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
