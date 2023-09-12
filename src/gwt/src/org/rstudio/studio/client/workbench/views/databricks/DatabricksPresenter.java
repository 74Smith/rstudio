/*
 * DatabricksPresenter.java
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

import com.google.gwt.core.client.GWT;
import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.workbench.WorkbenchView;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.ui.PaneManager;
import org.rstudio.studio.client.workbench.views.BasePresenter;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksEvent;

import com.google.inject.Inject;

public class DatabricksPresenter extends BasePresenter
{
   public interface Binder extends CommandBinder<Commands, DatabricksPresenter> {}

   public interface Display extends WorkbenchView {
      // TODO
   }

   @Inject
   public DatabricksPresenter(Display display,
                              Binder binder,
                              Commands commands,
                              GlobalDisplay globalDisplay,
                              PaneManager paneManager)
   {
      super(display);
      
      display_ = display;
      globalDisplay_ = globalDisplay;
      commands_ = commands;
      paneManager_ = paneManager;
      binder.bind(commands, this);
   }

   void onDatabricksUi(DatabricksEvent event) {
      this.onActivateDatabricks();
   }

   @Handler
   public void onActivateDatabricks()
   {
      paneManager_.activateTab(PaneManager.Tab.Databricks);
      this.display_.bringToFront();
   }

   // injected
   private final Display display_;
   private final GlobalDisplay globalDisplay_;
   private final Commands commands_;
   private final PaneManager paneManager_;
   private static final DatabricksConstants constants_ = GWT.create(DatabricksConstants.class);
}
