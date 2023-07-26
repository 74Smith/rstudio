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

import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.HtmlMessageListener;
import org.rstudio.core.client.widget.RStudioThemedFrame;
import org.rstudio.studio.client.common.AutoGlassPanel;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;
import org.rstudio.studio.client.workbench.ui.WorkbenchPane;
import com.google.gwt.core.client.GWT;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;

public class DatabricksPane extends WorkbenchPane 
                            implements DatabricksPresenter.Display {
   @Inject
   public DatabricksPane(GlobalDisplay globalDisplay,
                         Commands commands,
                         UserPrefs userPrefs,
                         HtmlMessageListener htmlMessageListener)
   {
      super(constants_.databricksTitle());

      globalDisplay_ = globalDisplay;
      commands_ = commands;
      userPrefs_ = userPrefs;
      htmlMessageListener_ = htmlMessageListener;
      ensureWidget();
   }

   @Override
   protected Widget createMainWidget() {
      frame_ = new RStudioThemedFrame(
         constants_.databricksTitle(),
         null,
         RES.styles().getText(),
         null,
         false,
         true);
      
      frame_.setSize("100%", "100%");
      frame_.setStylePrimaryName("rstudio-HelpFrame"); // maybe create rstudio-DatabricksFrame?
      ElementIds.assignElementId(frame_.getElement(), ElementIds.DATABRICKS_FRAME);
      frame_.setSrcUrl("http://127.0.0.1:3003");
      return new AutoGlassPanel(frame_);
   }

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

   private GlobalDisplay globalDisplay_;
   private final Commands commands_;
   private UserPrefs userPrefs_;
   private RStudioThemedFrame frame_;
   private HtmlMessageListener htmlMessageListener_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
